# Compile-check every header and source under src/ without linking.
#   make          -> check everything (keeps going past errors)
#   make CXX=g++  -> use a different compiler

CXX      ?= clang++
CXXFLAGS ?= -std=c++20 -Wall -Wextra -pedantic
CPPFLAGS += -Isrc

HEADERS := $(wildcard src/*.h src/*.hpp)
SOURCES := $(wildcard src/*.cpp)

# Report every broken file, not just the first one.
MAKEFLAGS += --keep-going

.PHONY: check
check: $(addprefix check/,$(HEADERS) $(SOURCES))
	@echo "all files compile"

# Each header is checked on its own, so it must include everything it uses.
check/%.h check/%.hpp:
	@echo "checking $(patsubst check/%,%,$@)"
	@$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fsyntax-only -x c++ $(patsubst check/%,%,$@)

check/%.cpp:
	@echo "checking $*.cpp"
	@$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fsyntax-only $*.cpp
