#include "log.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>

static const char* PLIK_LOGU = "symulacja.log";
static int fd_logu = -1;

static int otworz_plik(int flagi) {
    fd_logu = open(PLIK_LOGU, O_WRONLY | O_APPEND | O_CLOEXEC | flagi, 0600);
    if (fd_logu == -1) {
        perror("open symulacja.log");
        return -1;
    }
    return 0;
}

int log_utworz() { return otworz_plik(O_CREAT | O_TRUNC); }

int log_otworz() { return otworz_plik(0); }

void log_zapisz(const char* format, ...) {
    struct timespec teraz;
    struct tm czas;
    clock_gettime(CLOCK_REALTIME, &teraz);
    localtime_r(&teraz.tv_sec, &czas);

    char linia[512];
    int dlugosc = snprintf(linia, sizeof linia, "[%02d:%02d:%02d.%03ld][%d] ", czas.tm_hour,
                           czas.tm_min, czas.tm_sec, teraz.tv_nsec / 1000000, getpid());
    int wolne = sizeof linia - dlugosc - 1;

    va_list argumenty;
    va_start(argumenty, format);
    int tresc = vsnprintf(linia + dlugosc, wolne, format, argumenty);
    va_end(argumenty);
    if (tresc < 0) return;
    dlugosc += tresc < wolne ? tresc : wolne - 1;
    linia[dlugosc++] = '\n';
    linia[dlugosc] = '\0';

    fputs(linia, stdout);
    fflush(stdout);

    if (fd_logu == -1) return;
    while (write(fd_logu, linia, dlugosc) == -1) {
        if (errno == EINTR) continue;
        perror("write symulacja.log");
        return;
    }
}

void log_zamknij() {
    if (fd_logu != -1 && close(fd_logu) == -1) perror("close symulacja.log");
    fd_logu = -1;
}
