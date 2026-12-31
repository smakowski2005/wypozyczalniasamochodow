CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g

all: kierownik pracownik klient generator

kierownik: src/kierownik.cpp src/blad.cpp src/blad.h src/ipc.cpp src/ipc.h src/log.cpp src/log.h src/parametry.cpp src/parametry.h src/common.h
	$(CXX) $(CXXFLAGS) -o kierownik src/kierownik.cpp src/blad.cpp src/ipc.cpp src/log.cpp src/parametry.cpp

pracownik: src/pracownik.cpp src/blad.cpp src/blad.h src/ipc.cpp src/ipc.h src/log.cpp src/log.h src/parametry.cpp src/parametry.h src/common.h
	$(CXX) $(CXXFLAGS) -o pracownik src/pracownik.cpp src/blad.cpp src/ipc.cpp src/log.cpp src/parametry.cpp

klient: src/klient.cpp src/blad.cpp src/blad.h src/ipc.cpp src/ipc.h src/log.cpp src/log.h src/common.h
	$(CXX) $(CXXFLAGS) -o klient src/klient.cpp src/blad.cpp src/ipc.cpp src/log.cpp

generator: src/generator.cpp src/blad.cpp src/blad.h src/log.cpp src/log.h src/parametry.cpp src/parametry.h src/common.h
	$(CXX) $(CXXFLAGS) -o generator src/generator.cpp src/blad.cpp src/log.cpp src/parametry.cpp

clean:
	rm -f kierownik pracownik klient generator
