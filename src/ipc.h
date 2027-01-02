#pragma once

#include "common.h"

int pamiec_utworz();
int pamiec_pobierz();
pid_t pamiec_tworca(int shm_id);
StanWspolny* pamiec_dolacz(int shm_id);
void pamiec_odlacz(StanWspolny* stan);
void pamiec_usun(int shm_id);

int semafory_utworz();
int semafory_pobierz();
void semafor_p(int sem_id, int nr);
void semafor_v(int sem_id, int nr);
void semafory_usun(int sem_id);

int kolejka_utworz();
int kolejka_pobierz();
void kolejka_wyslij(int kol_id, const Komunikat& kom);
void kolejka_odbierz(int kol_id, long typ, Komunikat* kom);
void kolejka_usun(int kol_id);
