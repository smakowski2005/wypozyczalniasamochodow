#include "common.h"
#include "log.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>

static bool na_liczbe(const char* tekst, long min, long max, int* wynik) {
    char* koniec;
    errno = 0;
    long w = strtol(tekst, &koniec, 10);
    if (errno != 0 || koniec == tekst || *koniec != '\0' || w < min || w > max)
        return false;
    *wynik = static_cast<int>(w);
    return true;
}

static void losuj_flote(StanWspolny* s) {
    s->liczba_aut = 0;
    for (int k = 0; k < LICZBA_KLAS; k++) {
        int pozostalo = s->limity[k];
        for (int p = 0; p < LICZBA_PUNKTOW; p++) {
            int ile = rand() % (MAKS_AUT_KLASY_W_PUNKCIE + 1);
            if (ile > pozostalo) ile = pozostalo;
            pozostalo -= ile;
            for (int i = 0; i < ile; i++) {
                Auto& a = s->auta[s->liczba_aut];
                a.id = s->liczba_aut + 1;
                a.klasa = k;
                a.punkt = p;
                a.stan = AUTO_WOLNE;
                a.klient = 0;
                s->liczba_aut++;
            }
        }
    }
}

static void wypisz_flote(const StanWspolny* s) {
    int tabela[LICZBA_KLAS][LICZBA_PUNKTOW] = {};
    for (int i = 0; i < s->liczba_aut; i++)
        tabela[s->auta[i].klasa][s->auta[i].punkt]++;

    log_zapisz("Flota: %d aut", s->liczba_aut);
    log_zapisz("klasa   W1  W2  W3  W4  W5 | suma/limit");
    for (int k = 0; k < LICZBA_KLAS; k++) {
        int suma = 0;
        for (int p = 0; p < LICZBA_PUNKTOW; p++) suma += tabela[k][p];
        log_zapisz("%-5s %4d%4d%4d%4d%4d | %d/%d", nazwa_klasy(k), tabela[k][0], tabela[k][1],
                   tabela[k][2], tabela[k][3], tabela[k][4], suma, s->limity[k]);
    }
}

static void usun_ipc(int shm_id, int sem_id, int kol_id) {
    if (shmctl(shm_id, IPC_RMID, nullptr) == -1) perror("shmctl IPC_RMID");
    if (semctl(sem_id, 0, IPC_RMID) == -1) perror("semctl IPC_RMID");
    if (kol_id != -1 && msgctl(kol_id, IPC_RMID, nullptr) == -1) perror("msgctl IPC_RMID");
}

static void czekaj_na(pid_t pid, const char* kto) {
    int status;
    while (waitpid(pid, &status, 0) == -1) {
        if (errno == EINTR) continue;
        perror("waitpid");
        return;
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
        fprintf(stderr, "%s PID %d zakonczyl sie bledem (%d)\n", kto, pid, WEXITSTATUS(status));
}

int main(int argc, char* argv[]) {
    int limity[LICZBA_KLAS] = {15, 15, 10, 10, 8, 4};

    if (argc != 1 && argc != 1 + LICZBA_KLAS) {
        fprintf(stderr, "Uzycie: %s [K1 K2 K3 K4 K5 K6]\n", argv[0]);
        return 1;
    }
    if (argc == 1 + LICZBA_KLAS) {
        for (int k = 0; k < LICZBA_KLAS; k++) {
            if (!na_liczbe(argv[k + 1], 0, LICZBA_PUNKTOW * MAKS_AUT_KLASY_W_PUNKCIE, &limity[k])) {
                fprintf(stderr, "Niepoprawny limit K%d: '%s' (dozwolone 0..%d)\n", k + 1,
                        argv[k + 1], LICZBA_PUNKTOW * MAKS_AUT_KLASY_W_PUNKCIE);
                return 1;
            }
        }
    }

    key_t klucz_shm = ftok(".", ID_PAMIEC);
    key_t klucz_sem = ftok(".", ID_SEMAFOR);
    key_t klucz_kol = ftok(".", ID_KOLEJKA);
    if (klucz_shm == -1 || klucz_sem == -1 || klucz_kol == -1) {
        perror("ftok");
        return 1;
    }

    int shm_id = shmget(klucz_shm, sizeof(StanWspolny), IPC_CREAT | IPC_EXCL | 0600);
    if (shm_id == -1) {
        perror("shmget");
        return 1;
    }

    int sem_id = semget(klucz_sem, LICZBA_SEMAFOROW, IPC_CREAT | IPC_EXCL | 0600);
    if (sem_id == -1) {
        perror("semget");
        shmctl(shm_id, IPC_RMID, nullptr);
        return 1;
    }

    int kol_id = msgget(klucz_kol, IPC_CREAT | IPC_EXCL | 0600);
    if (kol_id == -1) {
        perror("msgget");
        usun_ipc(shm_id, sem_id, -1);
        return 1;
    }

    if (log_utworz() == -1) {
        usun_ipc(shm_id, sem_id, kol_id);
        return 1;
    }

    StanWspolny* stan = static_cast<StanWspolny*>(shmat(shm_id, nullptr, 0));
    if (stan == reinterpret_cast<StanWspolny*>(-1)) {
        perror("shmat");
        usun_ipc(shm_id, sem_id, kol_id);
        return 1;
    }

    srand(time(nullptr));
    memcpy(stan->limity, limity, sizeof limity);
    losuj_flote(stan);
    log_zapisz("Start symulacji: %d aut, %d klientow", stan->liczba_aut, LICZBA_KLIENTOW);
    wypisz_flote(stan);

    union semun arg;
    unsigned short wartosci[LICZBA_SEMAFOROW];
    wartosci[SEM_MUTEX] = 1;
    for (int p = 0; p < LICZBA_PUNKTOW; p++) wartosci[SEM_MIEJSCA + p] = MAKS_OCZEKUJACYCH;
    arg.array = wartosci;
    if (semctl(sem_id, 0, SETALL, arg) == -1) {
        perror("semctl SETALL");
        shmdt(stan);
        usun_ipc(shm_id, sem_id, kol_id);
        return 1;
    }

    fflush(stdout);
    pid_t pracownicy[LICZBA_PUNKTOW];
    int uruchomione = 0;
    for (int p = 0; p < LICZBA_PUNKTOW; p++) {
        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            break;
        }
        if (pid == 0) {
            char nr[4];
            snprintf(nr, sizeof nr, "%d", p + 1);
            execl("./pracownik", "pracownik", nr, static_cast<char*>(nullptr));
            perror("execl ./pracownik");
            _exit(1);
        }
        pracownicy[uruchomione++] = pid;
    }

    pid_t generator = fork();
    if (generator == -1) perror("fork");
    if (generator == 0) {
        char liczba[12];
        snprintf(liczba, sizeof liczba, "%d", LICZBA_KLIENTOW);
        execl("./generator", "generator", liczba, static_cast<char*>(nullptr));
        perror("execl ./generator");
        _exit(1);
    }

    printf("Wcisnij Enter, aby zakonczyc symulacje\n");
    fflush(stdout);
    int znak;
    while ((znak = getchar()) != '\n' && znak != EOF) {
    }

    if (generator != -1 && kill(generator, SIGTERM) == -1) perror("kill generator");

    for (int p = 0; p < LICZBA_PUNKTOW; p++) {
        Komunikat kom = {};
        kom.mtype = p + 1;
        kom.rodzaj = KOM_KONIEC;
        kom.nadawca = getpid();
        if (msgsnd(kol_id, &kom, ROZMIAR_KOMUNIKATU, 0) == -1) perror("msgsnd KONIEC");
    }

    for (int i = 0; i < uruchomione; i++) czekaj_na(pracownicy[i], "Pracownik");

    int wypozyczone = 0;
    for (int i = 0; i < stan->liczba_aut; i++)
        if (stan->auta[i].stan == AUTO_WYPOZYCZONE) wypozyczone++;
    int wszystkie = stan->liczba_aut;

    if (shmdt(stan) == -1) perror("shmdt");
    usun_ipc(shm_id, sem_id, kol_id);

    if (generator != -1) czekaj_na(generator, "Generator");
    log_zapisz("Koniec symulacji, wypozyczone auta: %d z %d", wypozyczone, wszystkie);
    log_zamknij();
    return 0;
}
