#pragma once

#include "common.h"

int pamiec_utworz();
int pamiec_pobierz();
StanWspolny* pamiec_dolacz(int shm_id);
void pamiec_odlacz(StanWspolny* stan);
void pamiec_usun(int shm_id);
