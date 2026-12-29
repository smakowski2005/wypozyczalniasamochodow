#pragma once

#include "common.h"

int pamiec_utworz();
int pamiec_pobierz();
StanWspolny* pamiec_dolacz(int shm_id);
void pamiec_odlacz(StanWspolny* stan);
void pamiec_usun(int shm_id);

int semafory_utworz();
int semafory_pobierz();
int semafor_p(int sem_id, int nr);
int semafor_v(int sem_id, int nr);
void semafory_usun(int sem_id);

int kolejka_utworz();
int kolejka_pobierz();
int kolejka_wyslij(int kol_id, const Komunikat& kom);
int kolejka_odbierz(int kol_id, long typ, Komunikat* kom);
void kolejka_usun(int kol_id);
