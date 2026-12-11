# Five C++ programs with one bug each. Find the bugs with gdb and lldb.
#
#   make             debug build (-O0 -g3) in build/debug/
#   make release     optimized build (-O2 -g) in build/release/
#   make clang       debug build with clang++ in build/clang-debug/ (for lldb)
#   make clean

MODE     ?= debug
OUT      := build/$(MODE)

CXXFLAGS += -std=c++23 -Wall -Wextra
ifeq ($(MODE),release)
  CXXFLAGS += -O2 -g
else
  CXXFLAGS += -O0 -g3
endif

PROGRAMS := $(patsubst src/%.cpp,$(OUT)/%,$(wildcard src/*.cpp))

.PHONY: all debug release clang clean

all: $(PROGRAMS)

debug:
	@$(MAKE) --no-print-directory MODE=debug

release:
	@$(MAKE) --no-print-directory MODE=release

# lldb reads clang's debug information best (with GCC 15's, it can print DWARF
# errors for some std::string members): pair g++ with gdb, clang++ with lldb.
clang:
	@$(MAKE) --no-print-directory CXX=clang++ OUT=build/clang-$(MODE)

$(OUT)/%: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

clean:
	rm -rf build
