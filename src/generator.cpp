#include "common.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/wait.h>
#include <unistd.h>

static volatile sig_atomic_t koniec = 0;

static void obsluga_sigterm(int) { koniec = 1; }

static void czekaj_ms(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    if (nanosleep(&ts, nullptr) == -1 && errno != EINTR) perror("nanosleep");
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

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = obsluga_sigterm;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGTERM, &sa, nullptr) == -1) {
        perror("sigaction");
        return 1;
    }

    srand(time(nullptr) ^ getpid());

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

    int bledy = 0;
    int status;
    while (true) {
        if (wait(&status) == -1) {
            if (errno == EINTR) continue;
            if (errno != ECHILD) perror("wait");
            break;
        }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) bledy++;
    }

    printf("[PID %d] Generator: obsluzono %d klientow, bledy: %d\n", getpid(), uruchomieni, bledy);
    return 0;
}
