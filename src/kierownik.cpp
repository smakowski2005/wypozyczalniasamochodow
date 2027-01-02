#include "blad.h"
#include "common.h"
#include "ipc.h"
#include "log.h"
#include "parametry.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <poll.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

static const int sygnaly[] = {SIGINT, SIGTERM, SIGHUP};
static volatile sig_atomic_t przerwanie = 0;
static volatile pid_t grupa_klientow = 0;

static void obsluga_przerwania(int sygnal) {
    int stary_errno = errno;
    przerwanie = sygnal;
    if (grupa_klientow > 0) kill(-grupa_klientow, SIGTERM);
    errno = stary_errno;
}

static void przygotuj_sygnaly(sigset_t* poprzednia) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = obsluga_przerwania;
    sigemptyset(&sa.sa_mask);
    for (int s : sygnaly) sigaddset(&sa.sa_mask, s);

    if (sigprocmask(SIG_BLOCK, &sa.sa_mask, poprzednia) == -1) zglos_blad("sigprocmask");
    for (int s : sygnaly)
        if (sigaction(s, &sa, nullptr) == -1) zglos_blad("sigaction");
}

static void przywroc_sygnaly(const sigset_t* maska) {
    for (int s : sygnaly) signal(s, SIG_DFL);
    if (sigprocmask(SIG_SETMASK, maska, nullptr) == -1) perror("sigprocmask");
}

struct Parametry {
    int limity[LICZBA_KLAS] = {15, 15, 10, 10, 8, 4};
    int liczba_klientow = DOMYSLNA_LICZBA_KLIENTOW;
    int czas_s = DOMYSLNY_CZAS_S;
};

static void wypisz_uzycie(const char* program) {
    fprintf(stderr, "Uzycie: %s [-n liczba_klientow] [-t czas_s] [K1 K2 K3 K4 K5 K6]\n", program);
}

static bool wczytaj_parametry(int argc, char* argv[], Parametry* param) {
    int opcja;
    while ((opcja = getopt(argc, argv, "n:t:")) != -1) {
        switch (opcja) {
            case 'n':
                if (!na_liczbe(optarg, 1, MAKS_KLIENTOW, &param->liczba_klientow)) {
                    fprintf(stderr, "Niepoprawna liczba klientow: '%s' (dozwolone 1..%d)\n", optarg,
                            MAKS_KLIENTOW);
                    return false;
                }
                break;
            case 't':
                if (!na_liczbe(optarg, MIN_CZAS_S, MAKS_CZAS_S, &param->czas_s)) {
                    fprintf(stderr, "Niepoprawny czas symulacji: '%s' (dozwolone %d..%d s)\n",
                            optarg, MIN_CZAS_S, MAKS_CZAS_S);
                    return false;
                }
                break;
            default:
                wypisz_uzycie(argv[0]);
                return false;
        }
    }

    int ile_limitow = argc - optind;
    if (ile_limitow != 0 && ile_limitow != LICZBA_KLAS) {
        wypisz_uzycie(argv[0]);
        return false;
    }
    const int maks = LICZBA_PUNKTOW * MAKS_AUT_KLASY_W_PUNKCIE;
    for (int k = 0; k < ile_limitow; k++) {
        const char* tekst = argv[optind + k];
        if (!na_liczbe(tekst, 0, maks, &param->limity[k])) {
            fprintf(stderr, "Niepoprawny limit K%d: '%s' (dozwolone 0..%d)\n", k + 1, tekst, maks);
            return false;
        }
    }
    return true;
}

static bool sprawdz_limit_procesow(int liczba_klientow) {
    struct rlimit limit;
    if (getrlimit(RLIMIT_NPROC, &limit) == -1) {
        perror("getrlimit");
        return false;
    }
    if (limit.rlim_cur == RLIM_INFINITY) return true;

    const rlim_t stale_procesy = 2 + LICZBA_PUNKTOW;
    const rlim_t potrzebne = stale_procesy + liczba_klientow;
    if (potrzebne <= limit.rlim_cur) return true;

    fprintf(stderr, "Za duzo klientow: potrzeba do %lu procesow, a limit uzytkownika to %lu\n",
            static_cast<unsigned long>(potrzebne), static_cast<unsigned long>(limit.rlim_cur));
    if (limit.rlim_cur > stale_procesy)
        fprintf(stderr, "Najwieksza dozwolona liczba klientow: %lu\n",
                static_cast<unsigned long>(limit.rlim_cur - stale_procesy));
    return false;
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
                a.klient = 0;
                s->liczba_aut++;
            }
        }
    }
}

static void wypisz_flote(const StanWspolny* s) {
    int tabela[LICZBA_KLAS][LICZBA_PUNKTOW] = {};
    for (int i = 0; i < s->liczba_aut; i++)
        tabela[s->auta[i].klasa][s->auta[i].punkt]++;

    log_zapisz("Flota: %d aut", s->liczba_aut);
    log_zapisz("klasa   W1  W2  W3  W4  W5 | suma/limit");
    for (int k = 0; k < LICZBA_KLAS; k++) {
        int suma = 0;
        for (int p = 0; p < LICZBA_PUNKTOW; p++) suma += tabela[k][p];
        log_zapisz("%-5s %4d%4d%4d%4d%4d | %d/%d", nazwa_klasy(k), tabela[k][0], tabela[k][1],
                   tabela[k][2], tabela[k][3], tabela[k][4], suma, s->limity[k]);
    }
}

struct Zasoby {
    int shm_id = -1;
    int sem_id = -1;
    int kol_id = -1;
    StanWspolny* stan = nullptr;
};

static void utworz_ipc(Zasoby& z) {
    z.shm_id = pamiec_utworz();
    z.sem_id = semafory_utworz();
    z.kol_id = kolejka_utworz();
    z.stan = pamiec_dolacz(z.shm_id);
}

static void usun_ipc(Zasoby& z) {
    if (z.stan != nullptr) pamiec_odlacz(z.stan);
    if (z.kol_id != -1) kolejka_usun(z.kol_id);
    if (z.sem_id != -1) semafory_usun(z.sem_id);
    if (z.shm_id != -1) pamiec_usun(z.shm_id);
    z = Zasoby();
}

static int pobierz_jesli_istnieje(int (*pobierz)()) {
    try {
        return pobierz();
    } catch (const BladSystemowy& blad) {
        if (blad.kod() != ENOENT) throw;
        return -1;
    }
}

static bool czy_dziala(pid_t pid) { return kill(pid, 0) == 0 || errno != ESRCH; }

static pid_t usun_pozostalosci() {
    Zasoby stare;
    stare.shm_id = pobierz_jesli_istnieje(pamiec_pobierz);
    if (stare.shm_id == -1) return 0;

    pid_t tworca = pamiec_tworca(stare.shm_id);
    if (czy_dziala(tworca)) {
        fprintf(stderr, "Symulacja juz dziala, kierownik PID %d\n", tworca);
        return 0;
    }
    stare.sem_id = pobierz_jesli_istnieje(semafory_pobierz);
    stare.kol_id = pobierz_jesli_istnieje(kolejka_pobierz);
    usun_ipc(stare);
    return tworca;
}

static void sprawdz_wynik(pid_t pid, int status, const char* kto) {
    if (WIFSIGNALED(status))
        fprintf(stderr, "%s PID %d zabity sygnalem %d\n", kto, pid, WTERMSIG(status));
    else if (WEXITSTATUS(status) != 0)
        fprintf(stderr, "%s PID %d zakonczyl sie bledem (%d)\n", kto, pid, WEXITSTATUS(status));
}

static void czekaj_na_klientow(Zasoby& z, pid_t generator, pid_t pracownicy[LICZBA_PUNKTOW]) {
    while (true) {
        int status;
        pid_t pid = waitpid(-1, &status, 0);
        if (pid == -1) {
            if (errno == EINTR) continue;
            perror("waitpid");
            return;
        }
        if (pid == generator) {
            if (!WIFSIGNALED(status) || WTERMSIG(status) != SIGTERM)
                sprawdz_wynik(pid, status, "Generator");
            grupa_klientow = 0;
            return;
        }

        for (int p = 0; p < LICZBA_PUNKTOW; p++)
            if (pracownicy[p] == pid) pracownicy[p] = -1;
        sprawdz_wynik(pid, status, "Pracownik");
        if (z.kol_id != -1) {
            log_zapisz("Kierownik: pracownik %d przerwal prace, zamykam wypozyczalnie", pid);
            kolejka_usun(z.kol_id);
            z.kol_id = -1;
        }
    }
}

static void zakoncz_pracownikow(const Zasoby& z, const pid_t pracownicy[LICZBA_PUNKTOW]) {
    for (int p = 0; p < LICZBA_PUNKTOW; p++) {
        if (pracownicy[p] == -1 || z.kol_id == -1) continue;
        Komunikat kom = {};
        kom.mtype = p + 1;
        kom.rodzaj = KOM_KONIEC;
        kom.nadawca = getpid();
        try {
            kolejka_wyslij(z.kol_id, kom);
        } catch (const BladSystemowy& blad) {
            obsluz_blad(blad);
        }
    }
    for (int p = 0; p < LICZBA_PUNKTOW; p++) {
        if (pracownicy[p] == -1) continue;
        int status;
        while (waitpid(pracownicy[p], &status, 0) == -1) {
            if (errno == EINTR) continue;
            perror("waitpid");
            return;
        }
        sprawdz_wynik(pracownicy[p], status, "Pracownik");
    }
}

static long teraz_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000;
}

enum PowodKonca { MINAL_CZAS, NA_ZADANIE, PRZERWANO };

static PowodKonca czekaj_na_koniec(int czas_s, const sigset_t* maska) {
    const long koniec = teraz_ms() + czas_s * 1000L;
    struct pollfd wejscie = {STDIN_FILENO, POLLIN, 0};

    while (true) {
        long zostalo = koniec - teraz_ms();
        if (zostalo <= 0) return MINAL_CZAS;

        struct timespec limit = {zostalo / 1000, (zostalo % 1000) * 1000000};
        int wynik = ppoll(&wejscie, 1, &limit, maska);
        if (przerwanie) return PRZERWANO;
        if (wynik == -1) {
            if (errno == EINTR) continue;
            perror("ppoll");
            return NA_ZADANIE;
        }
        if (wynik == 0) return MINAL_CZAS;

        char bufor[64];
        ssize_t n = read(STDIN_FILENO, bufor, sizeof bufor);
        if (n > 0 && memchr(bufor, '\n', n) != nullptr) return NA_ZADANIE;
        if (n == -1 && errno == EINTR) continue;
        if (n <= 0) wejscie.fd = -1;
    }
}

int main(int argc, char* argv[]) {
    Parametry param;
    if (!wczytaj_parametry(argc, argv, &param)) return 1;
    if (!sprawdz_limit_procesow(param.liczba_klientow)) return 1;

    Zasoby zasoby;
    sigset_t maska;
    pid_t poprzedni = 0;
    try {
        przygotuj_sygnaly(&maska);
        poprzedni = usun_pozostalosci();
        utworz_ipc(zasoby);
    } catch (const BladSystemowy& blad) {
        usun_ipc(zasoby);
        return obsluz_blad(blad);
    }

    if (log_utworz() == -1) {
        usun_ipc(zasoby);
        return 1;
    }

    if (poprzedni != 0)
        log_zapisz("Kierownik: usunieto zasoby po przerwanej symulacji, PID %d", poprzedni);

    StanWspolny* stan = zasoby.stan;
    srand(time(nullptr));
    memcpy(stan->limity, param.limity, sizeof param.limity);
    losuj_flote(stan);
    log_zapisz("Start symulacji: %d aut, %d klientow, czas %d s", stan->liczba_aut,
               param.liczba_klientow, param.czas_s);
    wypisz_flote(stan);

    fflush(stdout);
    pid_t pracownicy[LICZBA_PUNKTOW] = {-1, -1, -1, -1, -1};
    bool komplet = true;
    for (int p = 0; p < LICZBA_PUNKTOW; p++) {
        pid_t pid = fork();
        if (pid == -1) {
            perror("fork");
            komplet = false;
            break;
        }
        if (pid == 0) {
            przywroc_sygnaly(&maska);
            char nr[4];
            snprintf(nr, sizeof nr, "%d", p + 1);
            execl("./pracownik", "pracownik", nr, static_cast<char*>(nullptr));
            perror("execl ./pracownik");
            _exit(1);
        }
        pracownicy[p] = pid;
    }

    const pid_t kierownik = getpid();
    pid_t generator = komplet ? fork() : -1;
    if (komplet && generator == -1) perror("fork");
    if (generator == 0) {
        setpgid(0, 0);
        przywroc_sygnaly(&maska);
        if (prctl(PR_SET_PDEATHSIG, SIGTERM) == -1) perror("prctl");
        if (getppid() != kierownik) _exit(1);
        char liczba[12];
        char czas[12];
        snprintf(liczba, sizeof liczba, "%d", param.liczba_klientow);
        snprintf(czas, sizeof czas, "%d", param.czas_s);
        execl("./generator", "generator", liczba, czas, static_cast<char*>(nullptr));
        perror("execl ./generator");
        _exit(1);
    }

    if (generator != -1) {
        if (setpgid(generator, generator) == -1 && errno != EACCES) perror("setpgid");
        grupa_klientow = generator;
        printf("Symulacja potrwa %d s, Enter konczy ja wczesniej, Ctrl+C przerywa\n", param.czas_s);
        fflush(stdout);

        switch (czekaj_na_koniec(param.czas_s, &maska)) {
            case MINAL_CZAS:
                log_zapisz("Kierownik: minal czas symulacji, czekam na zwrot aut");
                break;
            case NA_ZADANIE:
                log_zapisz("Kierownik: zakonczenie na zadanie, czekam na zwrot aut");
                break;
            case PRZERWANO:
                break;
        }
        if (!przerwanie && kill(generator, SIGTERM) == -1) perror("kill generator");

        if (sigprocmask(SIG_SETMASK, &maska, nullptr) == -1) perror("sigprocmask");
        czekaj_na_klientow(zasoby, generator, pracownicy);
    }
    if (przerwanie) log_zapisz("Kierownik: przerwano sygnalem %d", static_cast<int>(przerwanie));
    zakoncz_pracownikow(zasoby, pracownicy);

    int wypozyczone = 0;
    for (int i = 0; i < stan->liczba_aut; i++)
        if (stan->auta[i].stan == AUTO_WYPOZYCZONE) wypozyczone++;
    int wszystkie = stan->liczba_aut;

    usun_ipc(zasoby);

    log_zapisz("Koniec symulacji, wypozyczone auta: %d z %d", wypozyczone, wszystkie);
    log_zamknij();
    return przerwanie ? 128 + przerwanie : 0;
}
