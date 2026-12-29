#include "common.h"
#include "ipc.h"
#include "log.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

static void zakoncz_po_bledzie(const char* funkcja) {
    if (errno == EIDRM || errno == EINVAL) {
        log_zapisz("Klient odchodzi, wypozyczalnia zamknieta");
        exit(0);
    }
    perror(funkcja);
    exit(1);
}

static Komunikat zapytaj(int kol_id, int sem_id, int punkt, Komunikat kom) {
    if (semafor_p(sem_id, SEM_MIEJSCA + punkt) == -1) zakoncz_po_bledzie("semop");

    while (msgsnd(kol_id, &kom, ROZMIAR_KOMUNIKATU, 0) == -1)
        if (errno != EINTR) zakoncz_po_bledzie("msgsnd");

    Komunikat odp;
    while (msgrcv(kol_id, &odp, ROZMIAR_KOMUNIKATU, getpid(), 0) == -1)
        if (errno != EINTR) zakoncz_po_bledzie("msgrcv");

    if (semafor_v(sem_id, SEM_MIEJSCA + punkt) == -1 && errno != EIDRM && errno != EINVAL)
        perror("semop");
    return odp;
}

int main() {
    srand(time(nullptr) ^ (getpid() << 8));
    int punkt = rand() % LICZBA_PUNKTOW;
    int klasa = rand() % LICZBA_KLAS;

    if (log_otworz() == -1) return 1;

    key_t klucz_kol = ftok(".", ID_KOLEJKA);
    if (klucz_kol == -1) {
        perror("ftok");
        return 1;
    }
    int sem_id = semafory_pobierz();
    int kol_id = sem_id == -1 ? -1 : msgget(klucz_kol, 0);
    if (kol_id == -1) {
        if (errno == ENOENT) {
            log_zapisz("Klient odchodzi, wypozyczalnia zamknieta");
            return 0;
        }
        perror(sem_id == -1 ? "semget" : "msgget");
        return 1;
    }

    log_zapisz("Klient przychodzi do W%d, chce auto klasy %s", punkt + 1,
           nazwa_klasy(klasa));

    Komunikat kom = {};
    kom.mtype = punkt + 1;
    kom.rodzaj = KOM_PROSBA;
    kom.nadawca = getpid();
    kom.klasa = klasa;
    Komunikat odp = zapytaj(kol_id, sem_id, punkt, kom);

    if (odp.rodzaj != KOM_WYDANO_AUTO) {
        log_zapisz("Klient: w W%d brak auta klasy %s, odchodzi", punkt + 1,
               nazwa_klasy(klasa));
        return 0;
    }

    unsigned czas_jazdy = 1 + rand() % MAKS_CZAS_JAZDY;
    log_zapisz("Klient: odebral w W%d auto #%d klasy %s, jedzie na %u s", punkt + 1,
           odp.id_auta, nazwa_klasy(klasa), czas_jazdy);
    while (czas_jazdy > 0) czas_jazdy = sleep(czas_jazdy);

    kom.rodzaj = KOM_ZWROT;
    kom.id_auta = odp.id_auta;
    odp = zapytaj(kol_id, sem_id, punkt, kom);

    if (odp.rodzaj != KOM_ZWROT_OK) {
        fprintf(stderr, "[PID %d] Klient: W%d nie przyjal zwrotu auta #%d\n", getpid(), punkt + 1,
                kom.id_auta);
        return 1;
    }
    log_zapisz("Klient: oddal auto #%d w W%d", kom.id_auta, punkt + 1);
    log_zamknij();
    return 0;
}
