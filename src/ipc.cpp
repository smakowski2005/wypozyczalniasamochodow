#include "ipc.h"

#include <cstdio>
#include <sys/ipc.h>
#include <sys/shm.h>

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
