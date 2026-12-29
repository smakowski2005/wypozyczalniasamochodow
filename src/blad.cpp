#include "blad.h"

#include <cerrno>
#include <cstdio>

void zglos_blad(const char* funkcja) {
    int kod = errno;
    throw BladSystemowy(funkcja, kod);
}

int obsluz_blad(const BladSystemowy& blad) {
    errno = blad.kod();
    perror(blad.what());
    return 1;
}
