# make        -> same as make check
# make check  -> 1. compile every header under src/ on its own
#                   (catches a header that uses something it doesn't #include)
#                2. compile every header included twice in a row
#                   (catches a missing #pragma once / include guard)
#                3. build and link the whole program into build/
#                   (catches broken .cpp files, undefined and duplicate symbols)
# make build  -> just step 3
# make clean  -> delete build/
# make CXX=g++  -> use a different compiler

CXX      ?= clang++
CXXFLAGS ?= -std=c++20 -Wall -Wextra -pedantic
CPPFLAGS += -Isrc

BUILD_DIR := build
TARGET    := $(BUILD_DIR)/cppcpu
HEADERS   := $(shell find src -name '*.h' -o -name '*.hpp')
SOURCES   := $(shell find src -name '*.cpp')
OBJECTS   := $(patsubst src/%.cpp,$(BUILD_DIR)/%.o,$(SOURCES))
DEPS      := $(OBJECTS:.o=.d)

# Report every broken file, not just the first one.
MAKEFLAGS += --keep-going

.PHONY: check build clean
check: $(addprefix check/,$(HEADERS)) $(TARGET)
	@echo "all checks passed: headers are self-contained and guarded, program links"

check/%:
	@echo "checking $*"
	@printf '#include "%s"\n' $* \
	  | $(CXX) $(CPPFLAGS) $(CXXFLAGS) -fsyntax-only -x c++ -
	@printf '#include "%s"\n#include "%s"\n' $* $* \
	  | $(CXX) $(CPPFLAGS) $(CXXFLAGS) -fsyntax-only -x c++ - \
	  || { echo "  -> $* breaks when included twice: add #pragma once"; exit 1; }

build: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(LDFLAGS) $^ -o $@

# -MMD -MP write a .d file next to each .o listing the headers it includes,
# so editing a header rebuilds only the .cpp files that use it.
$(BUILD_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
