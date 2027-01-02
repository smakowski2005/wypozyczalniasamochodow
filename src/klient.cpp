#include "blad.h"
#include "common.h"
#include "ipc.h"
#include "log.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <unistd.h>

static bool czy_zamknieta(const BladSystemowy& blad) {
    return blad.kod() == ENOENT || blad.kod() == EIDRM || blad.kod() == EINVAL;
}

static Komunikat zapytaj(int kol_id, int sem_id, int punkt, const Komunikat& kom) {
    Komunikat odp;
    semafor_p(sem_id, SEM_MIEJSCA + punkt);
    kolejka_wyslij(kol_id, kom);
    kolejka_odbierz(kol_id, getpid(), &odp);
    try {
        semafor_v(sem_id, SEM_MIEJSCA + punkt);
    } catch (const BladSystemowy& blad) {
        if (!czy_zamknieta(blad)) throw;
    }
    return odp;
}

static int losuj_grupe() {
    if (rand() % 2 == 0) return 1;
    return 2 + rand() % (MAKS_GRUPA - 1);
}

static int obsluz_wizyte() {
    int punkt = rand() % LICZBA_PUNKTOW;
    int klasa = rand() % LICZBA_KLAS;
    int grupa = losuj_grupe();

    int sem_id = semafory_pobierz();
    int kol_id = kolejka_pobierz();

    if (grupa == 1)
        log_zapisz("Klient przychodzi do W%d sam, chce auto klasy %s", punkt + 1, nazwa_klasy(klasa));
    else
        log_zapisz("Klient przychodzi do W%d w grupie %d osob, chce auto klasy %s", punkt + 1, grupa,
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
    return 0;
}

int main() {
    if (log_otworz() == -1) return 1;
    srand(time(nullptr) ^ (getpid() << 8));

    int wynik = 0;
    try {
        wynik = obsluz_wizyte();
    } catch (const BladSystemowy& blad) {
        if (czy_zamknieta(blad))
            log_zapisz("Klient odchodzi, wypozyczalnia zamknieta");
        else
            wynik = obsluz_blad(blad);
    }
    log_zamknij();
    return wynik;
}
