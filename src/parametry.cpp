#include "parametry.h"

#include <cerrno>
#include <cstdlib>

bool na_liczbe(const char* tekst, long min, long max, int* wynik) {
    char* koniec;
    errno = 0;
    long w = strtol(tekst, &koniec, 10);
    if (errno != 0 || koniec == tekst || *koniec != '\0' || w < min || w > max)
        return false;
    *wynik = static_cast<int>(w);
    return true;
}
