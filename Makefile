CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -g

kierownik: src/kierownik.cpp src/common.h
	$(CXX) $(CXXFLAGS) -o kierownik src/kierownik.cpp

clean:
	rm -f kierownik
