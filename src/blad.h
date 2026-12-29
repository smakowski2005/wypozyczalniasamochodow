#pragma once

#include <stdexcept>
#include <string>

class BladSystemowy : public std::runtime_error {
public:
    BladSystemowy(const std::string& funkcja, int kod) : std::runtime_error(funkcja), kod_(kod) {}
    int kod() const { return kod_; }

private:
    int kod_;
};

[[noreturn]] void zglos_blad(const char* funkcja);
int obsluz_blad(const BladSystemowy& blad);
