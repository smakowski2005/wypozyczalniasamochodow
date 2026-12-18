#include "common.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/ipc.h>
#include <sys/shm.h>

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
                s->liczba_aut++;
            }
        }
    }
}

static void wypisz_flote(const StanWspolny* s) {
    int tabela[LICZBA_KLAS][LICZBA_PUNKTOW] = {};
    for (int i = 0; i < s->liczba_aut; i++)
        tabela[s->auta[i].klasa][s->auta[i].punkt]++;

    printf("Flota: %d aut\n", s->liczba_aut);
    printf("klasa   W1  W2  W3  W4  W5 | suma/limit\n");
    for (int k = 0; k < LICZBA_KLAS; k++) {
        int suma = 0;
        printf("%-5s ", nazwa_klasy(k));
        for (int p = 0; p < LICZBA_PUNKTOW; p++) {
            printf("%4d", tabela[k][p]);
            suma += tabela[k][p];
        }
        printf(" | %d/%d\n", suma, s->limity[k]);
    }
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

    key_t klucz = ftok(".", 'S');
    if (klucz == -1) {
        perror("ftok");
        return 1;
    }

    int shm_id = shmget(klucz, sizeof(StanWspolny), IPC_CREAT | IPC_EXCL | 0600);
    if (shm_id == -1) {
        perror("shmget");
        return 1;
    }

    StanWspolny* stan = static_cast<StanWspolny*>(shmat(shm_id, nullptr, 0));
    if (stan == reinterpret_cast<StanWspolny*>(-1)) {
        perror("shmat");
        shmctl(shm_id, IPC_RMID, nullptr);
        return 1;
    }

    srand(time(nullptr));
    memcpy(stan->limity, limity, sizeof limity);
    losuj_flote(stan);
    wypisz_flote(stan);

    if (shmdt(stan) == -1) perror("shmdt");
    if (shmctl(shm_id, IPC_RMID, nullptr) == -1) perror("shmctl IPC_RMID");
    return 0;
}
