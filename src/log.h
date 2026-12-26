#pragma once

int log_utworz();
int log_otworz();
void log_zapisz(const char* format, ...) __attribute__((format(printf, 1, 2)));
void log_zamknij();
