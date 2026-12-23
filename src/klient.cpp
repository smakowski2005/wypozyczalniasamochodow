#include "common.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <unistd.h>

static void zakoncz_po_bledzie(const char* funkcja) {
    if (errno == EIDRM || errno == EINVAL) {
        printf("[PID %d] Klient odchodzi, wypozyczalnia zamknieta\n", getpid());
        exit(0);
    }
    perror(funkcja);
    exit(1);
}

static void zajmij_miejsce(int sem_id, int punkt) {
    struct sembuf op = {static_cast<unsigned short>(SEM_MIEJSCA + punkt), -1, SEM_UNDO};
    while (semop(sem_id, &op, 1) == -1)
        if (errno != EINTR) zakoncz_po_bledzie("semop");
}

static void zwolnij_miejsce(int sem_id, int punkt) {
    struct sembuf op = {static_cast<unsigned short>(SEM_MIEJSCA + punkt), 1, SEM_UNDO};
    while (semop(sem_id, &op, 1) == -1) {
        if (errno == EINTR) continue;
        if (errno != EIDRM && errno != EINVAL) perror("semop");
        return;
    }
}

static Komunikat zapytaj(int kol_id, int sem_id, int punkt, Komunikat kom) {
    zajmij_miejsce(sem_id, punkt);

    while (msgsnd(kol_id, &kom, ROZMIAR_KOMUNIKATU, 0) == -1)
        if (errno != EINTR) zakoncz_po_bledzie("msgsnd");

    Komunikat odp;
    while (msgrcv(kol_id, &odp, ROZMIAR_KOMUNIKATU, getpid(), 0) == -1)
        if (errno != EINTR) zakoncz_po_bledzie("msgrcv");

    zwolnij_miejsce(sem_id, punkt);
    return odp;
}

int main() {
    srand(time(nullptr) ^ (getpid() << 8));
    int punkt = rand() % LICZBA_PUNKTOW;
    int klasa = rand() % LICZBA_KLAS;

    key_t klucz_sem = ftok(".", ID_SEMAFOR);
    key_t klucz_kol = ftok(".", ID_KOLEJKA);
    if (klucz_sem == -1 || klucz_kol == -1) {
        perror("ftok");
        return 1;
    }
    int sem_id = semget(klucz_sem, LICZBA_SEMAFOROW, 0);
    int kol_id = sem_id == -1 ? -1 : msgget(klucz_kol, 0);
    if (kol_id == -1) {
        if (errno == ENOENT) {
            printf("[PID %d] Klient odchodzi, wypozyczalnia zamknieta\n", getpid());
            return 0;
        }
        perror(sem_id == -1 ? "semget" : "msgget");
        return 1;
    }

    printf("[PID %d] Klient przychodzi do W%d, chce auto klasy %s\n", getpid(), punkt + 1,
           nazwa_klasy(klasa));
    fflush(stdout);

    Komunikat kom = {};
    kom.mtype = punkt + 1;
    kom.rodzaj = KOM_PROSBA;
    kom.nadawca = getpid();
    kom.klasa = klasa;
    Komunikat odp = zapytaj(kol_id, sem_id, punkt, kom);

    if (odp.rodzaj != KOM_WYDANO_AUTO) {
        printf("[PID %d] Klient: w W%d brak auta klasy %s, odchodzi\n", getpid(), punkt + 1,
               nazwa_klasy(klasa));
        return 0;
    }

    unsigned czas_jazdy = 1 + rand() % MAKS_CZAS_JAZDY;
    printf("[PID %d] Klient: odebral w W%d auto #%d klasy %s, jedzie na %u s\n", getpid(), punkt + 1,
           odp.id_auta, nazwa_klasy(klasa), czas_jazdy);
    fflush(stdout);
    while (czas_jazdy > 0) czas_jazdy = sleep(czas_jazdy);

    kom.rodzaj = KOM_ZWROT;
    kom.id_auta = odp.id_auta;
    odp = zapytaj(kol_id, sem_id, punkt, kom);

    if (odp.rodzaj != KOM_ZWROT_OK) {
        fprintf(stderr, "[PID %d] Klient: W%d nie przyjal zwrotu auta #%d\n", getpid(), punkt + 1,
                kom.id_auta);
        return 1;
    }
    printf("[PID %d] Klient: oddal auto #%d w W%d\n", getpid(), kom.id_auta, punkt + 1);
    return 0;
}
