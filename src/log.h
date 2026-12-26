#pragma once

int log_utworz();
void log_zapisz(const char* format, ...) __attribute__((format(printf, 1, 2)));
void log_zamknij();
