#include "ipc.h"

#include <cerrno>
#include <cstdio>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <sys/sem.h>
#include <sys/shm.h>

union semun {
    int val;
    struct semid_ds* buf;
    unsigned short* array;
};

static int otworz_pamiec(size_t rozmiar, int flagi) {
    key_t klucz = ftok(".", ID_PAMIEC);
    if (klucz == -1) {
        perror("ftok");
        return -1;
    }
    int shm_id = shmget(klucz, rozmiar, flagi);
    if (shm_id == -1) perror("shmget");
    return shm_id;
}

int pamiec_utworz() { return otworz_pamiec(sizeof(StanWspolny), IPC_CREAT | IPC_EXCL | 0600); }

int pamiec_pobierz() { return otworz_pamiec(0, 0); }

StanWspolny* pamiec_dolacz(int shm_id) {
    void* adres = shmat(shm_id, nullptr, 0);
    if (adres == reinterpret_cast<void*>(-1)) {
        perror("shmat");
        return nullptr;
    }
    return static_cast<StanWspolny*>(adres);
}

void pamiec_odlacz(StanWspolny* stan) {
    if (shmdt(stan) == -1) perror("shmdt");
}

void pamiec_usun(int shm_id) {
    if (shmctl(shm_id, IPC_RMID, nullptr) == -1) perror("shmctl IPC_RMID");
}

static int otworz_semafory(int flagi) {
    key_t klucz = ftok(".", ID_SEMAFOR);
    if (klucz == -1) return -1;
    return semget(klucz, LICZBA_SEMAFOROW, flagi);
}

int semafory_utworz() {
    int sem_id = otworz_semafory(IPC_CREAT | IPC_EXCL | 0600);
    if (sem_id == -1) {
        perror("semget");
        return -1;
    }

    unsigned short wartosci[LICZBA_SEMAFOROW];
    wartosci[SEM_MUTEX] = 1;
    for (int p = 0; p < LICZBA_PUNKTOW; p++) wartosci[SEM_MIEJSCA + p] = MAKS_OCZEKUJACYCH;
    union semun arg;
    arg.array = wartosci;
    if (semctl(sem_id, 0, SETALL, arg) == -1) {
        perror("semctl SETALL");
        semafory_usun(sem_id);
        return -1;
    }
    return sem_id;
}

int semafory_pobierz() { return otworz_semafory(0); }

static int zmien_semafor(int sem_id, int nr, short zmiana) {
    struct sembuf op = {static_cast<unsigned short>(nr), zmiana, SEM_UNDO};
    while (semop(sem_id, &op, 1) == -1)
        if (errno != EINTR) return -1;
    return 0;
}

int semafor_p(int sem_id, int nr) { return zmien_semafor(sem_id, nr, -1); }

int semafor_v(int sem_id, int nr) { return zmien_semafor(sem_id, nr, 1); }

void semafory_usun(int sem_id) {
    if (semctl(sem_id, 0, IPC_RMID) == -1) perror("semctl IPC_RMID");
}

static int otworz_kolejke(int flagi) {
    key_t klucz = ftok(".", ID_KOLEJKA);
    if (klucz == -1) return -1;
    return msgget(klucz, flagi);
}

int kolejka_utworz() {
    int kol_id = otworz_kolejke(IPC_CREAT | IPC_EXCL | 0600);
    if (kol_id == -1) perror("msgget");
    return kol_id;
}

int kolejka_pobierz() { return otworz_kolejke(0); }

int kolejka_wyslij(int kol_id, const Komunikat& kom) {
    while (msgsnd(kol_id, &kom, ROZMIAR_KOMUNIKATU, 0) == -1)
        if (errno != EINTR) return -1;
    return 0;
}

int kolejka_odbierz(int kol_id, long typ, Komunikat* kom) {
    while (msgrcv(kol_id, kom, ROZMIAR_KOMUNIKATU, typ, 0) == -1)
        if (errno != EINTR) return -1;
    return 0;
}

void kolejka_usun(int kol_id) {
    if (msgctl(kol_id, IPC_RMID, nullptr) == -1) perror("msgctl IPC_RMID");
}
