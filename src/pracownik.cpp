#include "blad.h"
#include "common.h"
#include "ipc.h"
#include "log.h"

#include <cstdio>
#include <cstdlib>
#include <unistd.h>

static void policz_wolne(const StanWspolny* stan, int sem_id, int punkt, int ile[LICZBA_KLAS]) {
    for (int k = 0; k < LICZBA_KLAS; k++) ile[k] = 0;
    semafor_p(sem_id, SEM_MUTEX);
    for (int i = 0; i < stan->liczba_aut; i++)
        if (stan->auta[i].punkt == punkt && stan->auta[i].stan == AUTO_WOLNE)
            ile[stan->auta[i].klasa]++;
    semafor_v(sem_id, SEM_MUTEX);
}

static int wypozycz(StanWspolny* stan, int sem_id, int punkt, int klasa, pid_t klient) {
    int id = 0;
    semafor_p(sem_id, SEM_MUTEX);
    for (int i = 0; i < stan->liczba_aut; i++) {
        Auto& a = stan->auta[i];
        if (a.punkt == punkt && a.klasa == klasa && a.stan == AUTO_WOLNE) {
            a.stan = AUTO_WYPOZYCZONE;
            a.klient = klient;
            id = a.id;
            break;
        }
    }
    semafor_v(sem_id, SEM_MUTEX);
    return id;
}

static int przyjmij_zwrot(StanWspolny* stan, int sem_id, int punkt, int id, pid_t klient) {
    int przyjeto = 0;
    semafor_p(sem_id, SEM_MUTEX);
    if (id >= 1 && id <= stan->liczba_aut) {
        Auto& a = stan->auta[id - 1];
        if (a.stan == AUTO_WYPOZYCZONE && a.klient == klient) {
            a.stan = AUTO_WOLNE;
            a.klient = 0;
            a.punkt = punkt;
            przyjeto = 1;
        }
    }
    semafor_v(sem_id, SEM_MUTEX);
    return przyjeto;
}

static void obsluguj_klientow(StanWspolny* stan, int sem_id, int kol_id, int punkt) {
    int ile[LICZBA_KLAS];
    policz_wolne(stan, sem_id, punkt, ile);
    log_zapisz("Pracownik W%d: A=%d B=%d C=%d D=%d SUV=%d VAN=%d", punkt + 1,
           ile[KLASA_A], ile[KLASA_B], ile[KLASA_C], ile[KLASA_D], ile[KLASA_SUV], ile[KLASA_VAN]);

    while (true) {
        Komunikat kom;
        kolejka_odbierz(kol_id, punkt + 1, &kom);
        if (kom.rodzaj == KOM_KONIEC) {
            log_zapisz("Pracownik W%d konczy prace", punkt + 1);
            break;
        }
        if (kom.rodzaj == KOM_PROSBA) {
            int id = wypozycz(stan, sem_id, punkt, kom.klasa, kom.nadawca);

            Komunikat odp = {};
            odp.mtype = kom.nadawca;
            odp.rodzaj = id > 0 ? KOM_WYDANO_AUTO : KOM_BRAK_AUTA;
            odp.nadawca = getpid();
            odp.klasa = kom.klasa;
            odp.id_auta = id;
            if (id > 0)
                log_zapisz("Pracownik W%d: wydano auto #%d klasy %s klientowi %d",
                       punkt + 1, id, nazwa_klasy(kom.klasa), kom.nadawca);
            else
                log_zapisz("Pracownik W%d: brak auta klasy %s dla klienta %d",
                       punkt + 1, nazwa_klasy(kom.klasa), kom.nadawca);
            kolejka_wyslij(kol_id, odp);
        }
        if (kom.rodzaj == KOM_ZWROT) {
            int przyjeto = przyjmij_zwrot(stan, sem_id, punkt, kom.id_auta, kom.nadawca);

            Komunikat odp = {};
            odp.mtype = kom.nadawca;
            odp.rodzaj = przyjeto ? KOM_ZWROT_OK : KOM_ZWROT_BLAD;
            odp.nadawca = getpid();
            odp.klasa = kom.klasa;
            odp.id_auta = kom.id_auta;
            log_zapisz("Pracownik W%d: %s auto #%d od klienta %d", punkt + 1,
                   przyjeto ? "przyjeto" : "odrzucono", kom.id_auta, kom.nadawca);
            kolejka_wyslij(kol_id, odp);
        }
    }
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

    if (log_otworz() == -1) return 1;

    int wynik = 0;
    StanWspolny* stan = nullptr;
    try {
        stan = pamiec_dolacz(pamiec_pobierz());
        int sem_id = semafory_pobierz();
        int kol_id = kolejka_pobierz();
        obsluguj_klientow(stan, sem_id, kol_id, punkt);
    } catch (const BladSystemowy& blad) {
        wynik = obsluz_blad(blad);
    }

    if (stan != nullptr) pamiec_odlacz(stan);
    log_zamknij();
    return wynik;
}
