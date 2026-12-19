CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g

all: kierownik pracownik

kierownik: src/kierownik.cpp src/common.h
	$(CXX) $(CXXFLAGS) -o kierownik src/kierownik.cpp

pracownik: src/pracownik.cpp src/common.h
	$(CXX) $(CXXFLAGS) -o pracownik src/pracownik.cpp

clean:
	rm -f kierownik pracownik
