#include "common.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <unistd.h>

int main() {
    srand(time(nullptr) ^ (getpid() << 8));
    int punkt = rand() % LICZBA_PUNKTOW;
    int klasa = rand() % LICZBA_KLAS;

    key_t klucz_kol = ftok(".", ID_KOLEJKA);
    if (klucz_kol == -1) {
        perror("ftok");
        return 1;
    }
    int kol_id = msgget(klucz_kol, 0);
    if (kol_id == -1) {
        perror("msgget");
        return 1;
    }

    printf("[PID %d] Klient przychodzi do W%d, chce auto klasy %s\n", getpid(), punkt + 1,
           nazwa_klasy(klasa));
    fflush(stdout);

    Komunikat prosba = {};
    prosba.mtype = punkt + 1;
    prosba.rodzaj = KOM_PROSBA;
    prosba.nadawca = getpid();
    prosba.klasa = klasa;
    while (msgsnd(kol_id, &prosba, ROZMIAR_KOMUNIKATU, 0) == -1) {
        if (errno == EINTR) continue;
        perror("msgsnd");
        return 1;
    }

    Komunikat odpowiedz;
    while (msgrcv(kol_id, &odpowiedz, ROZMIAR_KOMUNIKATU, getpid(), 0) == -1) {
        if (errno == EINTR) continue;
        if (errno == EIDRM) {
            printf("[PID %d] Klient odchodzi, wypozyczalnia zamknieta\n", getpid());
            return 0;
        }
        perror("msgrcv");
        return 1;
    }

    if (odpowiedz.rodzaj == KOM_WYDANO_AUTO)
        printf("[PID %d] Klient: odebral w W%d auto #%d klasy %s\n", getpid(), punkt + 1,
               odpowiedz.id_auta, nazwa_klasy(klasa));
    else
        printf("[PID %d] Klient: w W%d brak auta klasy %s, odchodzi\n", getpid(), punkt + 1,
               nazwa_klasy(klasa));
    return 0;
}
