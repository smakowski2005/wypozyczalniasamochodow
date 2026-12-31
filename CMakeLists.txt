cmake_minimum_required(VERSION 3.10)
project(wypozyczalniasamochodow CXX)

set(CMAKE_CXX_STANDARD 17)

add_executable(kierownik src/kierownik.cpp src/blad.cpp src/ipc.cpp src/log.cpp src/parametry.cpp)
add_executable(pracownik src/pracownik.cpp src/blad.cpp src/ipc.cpp src/log.cpp src/parametry.cpp)
add_executable(klient src/klient.cpp src/blad.cpp src/ipc.cpp src/log.cpp)
add_executable(generator src/generator.cpp src/blad.cpp src/log.cpp src/parametry.cpp)
