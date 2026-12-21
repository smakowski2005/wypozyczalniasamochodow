#include "common.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>
#include <unistd.h>

static int sem_op(int sem_id, int zmiana) {
    struct sembuf op = {0, static_cast<short>(zmiana), SEM_UNDO};
    while (semop(sem_id, &op, 1) == -1) {
        if (errno != EINTR) {
            perror("semop");
            return -1;
        }
    }
    return 0;
}

static int policz_wolne(const StanWspolny* stan, int sem_id, int punkt, int ile[LICZBA_KLAS]) {
    for (int k = 0; k < LICZBA_KLAS; k++) ile[k] = 0;
    if (sem_op(sem_id, -1) == -1) return -1;
    for (int i = 0; i < stan->liczba_aut; i++)
        if (stan->auta[i].punkt == punkt && stan->auta[i].stan == AUTO_WOLNE)
            ile[stan->auta[i].klasa]++;
    return sem_op(sem_id, 1);
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uzycie: %s <nr_punktu 1..%d>\n", argv[0], LICZBA_PUNKTOW);
        return 1;
    }
    char* koniec;
    long nr = strtol(argv[1], &koniec, 10);
    if (koniec == argv[1] || *koniec != '\0' || nr < 1 || nr > LICZBA_PUNKTOW) {
        fprintf(stderr, "Niepoprawny numer punktu: '%s'\n", argv[1]);
        return 1;
    }
    int punkt = static_cast<int>(nr) - 1;

    key_t klucz_shm = ftok(".", ID_PAMIEC);
    key_t klucz_sem = ftok(".", ID_SEMAFOR);
    key_t klucz_kol = ftok(".", ID_KOLEJKA);
    if (klucz_shm == -1 || klucz_sem == -1 || klucz_kol == -1) {
        perror("ftok");
        return 1;
    }

    int shm_id = shmget(klucz_shm, 0, 0);
    if (shm_id == -1) {
        perror("shmget");
        return 1;
    }
    int sem_id = semget(klucz_sem, 1, 0);
    if (sem_id == -1) {
        perror("semget");
        return 1;
    }

    int kol_id = msgget(klucz_kol, 0);
    if (kol_id == -1) {
        perror("msgget");
        return 1;
    }

    StanWspolny* stan = static_cast<StanWspolny*>(shmat(shm_id, nullptr, 0));
    if (stan == reinterpret_cast<StanWspolny*>(-1)) {
        perror("shmat");
        return 1;
    }

    int ile[LICZBA_KLAS];
    if (policz_wolne(stan, sem_id, punkt, ile) == -1) {
        shmdt(stan);
        return 1;
    }

    printf("[PID %d] Pracownik W%d: A=%d B=%d C=%d D=%d SUV=%d VAN=%d\n", getpid(), punkt + 1,
           ile[KLASA_A], ile[KLASA_B], ile[KLASA_C], ile[KLASA_D], ile[KLASA_SUV], ile[KLASA_VAN]);
    fflush(stdout);

    while (true) {
        Komunikat kom;
        if (msgrcv(kol_id, &kom, ROZMIAR_KOMUNIKATU, punkt + 1, 0) == -1) {
            if (errno == EINTR) continue;
            perror("msgrcv");
            break;
        }
        if (kom.rodzaj == KOM_KONIEC) {
            printf("[PID %d] Pracownik W%d konczy prace\n", getpid(), punkt + 1);
            break;
        }
        if (kom.rodzaj == KOM_PROSBA) {
            if (policz_wolne(stan, sem_id, punkt, ile) == -1) break;

            Komunikat odp = {};
            odp.mtype = kom.nadawca;
            odp.rodzaj = ile[kom.klasa] > 0 ? KOM_JEST_AUTO : KOM_BRAK_AUTA;
            odp.nadawca = getpid();
            odp.klasa = kom.klasa;
            printf("[PID %d] Pracownik W%d: klient %d pyta o klase %s, wolnych: %d\n", getpid(),
                   punkt + 1, kom.nadawca, nazwa_klasy(kom.klasa), ile[kom.klasa]);
            fflush(stdout);
            while (msgsnd(kol_id, &odp, ROZMIAR_KOMUNIKATU, 0) == -1) {
                if (errno == EINTR) continue;
                perror("msgsnd");
                break;
            }
        }
    }

    if (shmdt(stan) == -1) perror("shmdt");
    return 0;
}
