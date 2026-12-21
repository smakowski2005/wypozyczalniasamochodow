CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g

all: kierownik pracownik klient

kierownik: src/kierownik.cpp src/common.h
	$(CXX) $(CXXFLAGS) -o kierownik src/kierownik.cpp

pracownik: src/pracownik.cpp src/common.h
	$(CXX) $(CXXFLAGS) -o pracownik src/pracownik.cpp

klient: src/klient.cpp src/common.h
	$(CXX) $(CXXFLAGS) -o klient src/klient.cpp

clean:
	rm -f kierownik pracownik klient
