#include "blad.h"
#include "common.h"
#include "log.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t koniec = 0;
static volatile sig_atomic_t zakonczeni = 0;
static volatile sig_atomic_t bledy = 0;

static void obsluga_sigterm(int) { koniec = 1; }

static void obsluga_sigchld(int) {
    int stary_errno = errno;
    int status;
    while (waitpid(-1, &status, WNOHANG) > 0) {
        zakonczeni = zakonczeni + 1;
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) bledy = bledy + 1;
    }
    errno = stary_errno;
}

static void czekaj_ms(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    while (!koniec && nanosleep(&ts, &ts) == -1) {
        if (errno == EINTR) continue;
        perror("nanosleep");
        return;
    }
}

static void generuj_klientow(long liczba) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = obsluga_sigterm;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGTERM, &sa, nullptr) == -1) zglos_blad("sigaction SIGTERM");
    sa.sa_handler = obsluga_sigchld;
    sa.sa_flags = SA_NOCLDSTOP;
    if (sigaction(SIGCHLD, &sa, nullptr) == -1) zglos_blad("sigaction SIGCHLD");

    srand(time(nullptr) ^ getpid());

    log_zapisz("Generator: start, %ld klientow", liczba);

    int uruchomieni = 0;
    while (uruchomieni < liczba && !koniec) {
        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            break;
        }
        if (pid == 0) {
            execl("./klient", "klient", static_cast<char*>(nullptr));
            perror("execl ./klient");
            _exit(1);
        }
        uruchomieni++;
        czekaj_ms(rand() % (MAKS_ODSTEP_MS + 1));
    }

    sigset_t blokada, poprzednia;
    sigemptyset(&blokada);
    sigaddset(&blokada, SIGCHLD);
    if (sigprocmask(SIG_BLOCK, &blokada, &poprzednia) == -1) zglos_blad("sigprocmask");
    while (zakonczeni < uruchomieni) sigsuspend(&poprzednia);

    log_zapisz("Generator: obsluzono %d klientow, bledy: %d", uruchomieni,
           static_cast<int>(bledy));
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uzycie: %s <liczba_klientow 1..%d>\n", argv[0], MAKS_KLIENTOW);
        return 1;
    }
    char* reszta;
    errno = 0;
    long liczba = strtol(argv[1], &reszta, 10);
    if (errno != 0 || reszta == argv[1] || *reszta != '\0' || liczba < 1 || liczba > MAKS_KLIENTOW) {
        fprintf(stderr, "Niepoprawna liczba klientow: '%s' (dozwolone 1..%d)\n", argv[1], MAKS_KLIENTOW);
        return 1;
    }

    if (log_otworz() == -1) return 1;

    int wynik = 0;
    try {
        generuj_klientow(liczba);
    } catch (const BladSystemowy& blad) {
        wynik = obsluz_blad(blad);
    }
    log_zamknij();
    return wynik;
}
