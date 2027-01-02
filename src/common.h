#pragma once

#include <sys/types.h>

constexpr int LICZBA_PUNKTOW = 5;
constexpr int LICZBA_KLAS = 6;
constexpr int MAKS_AUT_KLASY_W_PUNKCIE = 5;
constexpr int MAX_AUT = LICZBA_PUNKTOW * LICZBA_KLAS * MAKS_AUT_KLASY_W_PUNKCIE;
constexpr int MAKS_CZAS_JAZDY = 5;
constexpr int MAKS_GRUPA = 9;
constexpr int DOMYSLNA_LICZBA_KLIENTOW = 30;
constexpr int MAKS_KLIENTOW = 10000;
constexpr int DOMYSLNY_CZAS_S = 15;
constexpr int MIN_CZAS_S = 5;
constexpr int MAKS_CZAS_S = 3600;

constexpr int SEM_MUTEX = 0;
constexpr int SEM_MIEJSCA = 1;
constexpr int LICZBA_SEMAFOROW = SEM_MIEJSCA + LICZBA_PUNKTOW;
constexpr int MAKS_OCZEKUJACYCH = 20;

constexpr int ID_PAMIEC = 'S';
constexpr int ID_SEMAFOR = 'M';
constexpr int ID_KOLEJKA = 'Q';

enum Klasa { KLASA_A, KLASA_B, KLASA_C, KLASA_D, KLASA_SUV, KLASA_VAN };

enum StanAuta { AUTO_WOLNE, AUTO_WYPOZYCZONE };

struct Auto {
    int id;
    int klasa;
    int punkt;
    int stan;
    pid_t klient;
};

struct StanWspolny {
    int limity[LICZBA_KLAS];
    int liczba_aut;
    Auto auta[MAX_AUT];
};

inline const char* nazwa_klasy(int k) {
    static const char* nazwy[LICZBA_KLAS] = {"A", "B", "C", "D", "SUV", "VAN"};
    return nazwy[k];
}

enum RodzajKomunikatu {
    KOM_KONIEC,
    KOM_PROSBA,
    KOM_WYDANO_AUTO,
    KOM_BRAK_AUTA,
    KOM_ZWROT,
    KOM_ZWROT_OK,
    KOM_ZWROT_BLAD
};

struct Komunikat {
    long mtype;
    int rodzaj;
    pid_t nadawca;
    int klasa;
    int id_auta;
};

constexpr size_t ROZMIAR_KOMUNIKATU = sizeof(Komunikat) - sizeof(long);
