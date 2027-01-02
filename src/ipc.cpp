#include "ipc.h"
#include "blad.h"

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

static key_t zrob_klucz(int id) {
    key_t klucz = ftok(".", id);
    if (klucz == -1) zglos_blad("ftok");
    return klucz;
}

static int otworz_pamiec(size_t rozmiar, int flagi) {
    int shm_id = shmget(zrob_klucz(ID_PAMIEC), rozmiar, flagi);
    if (shm_id == -1) zglos_blad("shmget");
    return shm_id;
}

int pamiec_utworz() { return otworz_pamiec(sizeof(StanWspolny), IPC_CREAT | IPC_EXCL | 0600); }

int pamiec_pobierz() { return otworz_pamiec(0, 0); }

pid_t pamiec_tworca(int shm_id) {
    struct shmid_ds opis;
    if (shmctl(shm_id, IPC_STAT, &opis) == -1) zglos_blad("shmctl IPC_STAT");
    return opis.shm_cpid;
}

StanWspolny* pamiec_dolacz(int shm_id) {
    void* adres = shmat(shm_id, nullptr, 0);
    if (adres == reinterpret_cast<void*>(-1)) zglos_blad("shmat");
    return static_cast<StanWspolny*>(adres);
}

void pamiec_odlacz(StanWspolny* stan) {
    if (shmdt(stan) == -1) perror("shmdt");
}

void pamiec_usun(int shm_id) {
    if (shmctl(shm_id, IPC_RMID, nullptr) == -1) perror("shmctl IPC_RMID");
}

static int otworz_semafory(int flagi) {
    int sem_id = semget(zrob_klucz(ID_SEMAFOR), LICZBA_SEMAFOROW, flagi);
    if (sem_id == -1) zglos_blad("semget");
    return sem_id;
}

int semafory_utworz() {
    int sem_id = otworz_semafory(IPC_CREAT | IPC_EXCL | 0600);

    unsigned short wartosci[LICZBA_SEMAFOROW];
    wartosci[SEM_MUTEX] = 1;
    for (int p = 0; p < LICZBA_PUNKTOW; p++) wartosci[SEM_MIEJSCA + p] = MAKS_OCZEKUJACYCH;
    union semun arg;
    arg.array = wartosci;
    if (semctl(sem_id, 0, SETALL, arg) == -1) {
        int kod = errno;
        semafory_usun(sem_id);
        errno = kod;
        zglos_blad("semctl SETALL");
    }
    return sem_id;
}

int semafory_pobierz() { return otworz_semafory(0); }

static void zmien_semafor(int sem_id, int nr, short zmiana) {
    struct sembuf op = {static_cast<unsigned short>(nr), zmiana, SEM_UNDO};
    while (semop(sem_id, &op, 1) == -1)
        if (errno != EINTR) zglos_blad("semop");
}

void semafor_p(int sem_id, int nr) { zmien_semafor(sem_id, nr, -1); }

void semafor_v(int sem_id, int nr) { zmien_semafor(sem_id, nr, 1); }

void semafory_usun(int sem_id) {
    if (semctl(sem_id, 0, IPC_RMID) == -1) perror("semctl IPC_RMID");
}

static int otworz_kolejke(int flagi) {
    int kol_id = msgget(zrob_klucz(ID_KOLEJKA), flagi);
    if (kol_id == -1) zglos_blad("msgget");
    return kol_id;
}

int kolejka_utworz() { return otworz_kolejke(IPC_CREAT | IPC_EXCL | 0600); }

int kolejka_pobierz() { return otworz_kolejke(0); }

void kolejka_wyslij(int kol_id, const Komunikat& kom) {
    while (msgsnd(kol_id, &kom, ROZMIAR_KOMUNIKATU, 0) == -1)
        if (errno != EINTR) zglos_blad("msgsnd");
}

void kolejka_odbierz(int kol_id, long typ, Komunikat* kom) {
    while (msgrcv(kol_id, kom, ROZMIAR_KOMUNIKATU, typ, 0) == -1)
        if (errno != EINTR) zglos_blad("msgrcv");
}

void kolejka_usun(int kol_id) {
    if (msgctl(kol_id, IPC_RMID, nullptr) == -1) perror("msgctl IPC_RMID");
}
