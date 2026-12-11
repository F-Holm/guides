# Usage:
#   make [-j8]            release build: build/release/{libgeometry.a,shapes,test_geometry}
#   make debug | asan     -O0 -g3 build | AddressSanitizer + UBSan build
#   make CXX=clang++      use the LLVM toolchain instead of GCC
#   make test             unit tests and CLI tests
#   make run              build, then run shapes on tests/sample.txt
#   make print-VAR        print a variable, e.g. make print-LIB_OBJS
#   make clean

MODE     ?= release
OUT      := build/$(MODE)

# Sources are found with wildcards; objects mirror the source tree under $(OUT):
#   src/geometry/circle.cpp -> build/release/geometry/circle.o
LIB_SRCS := $(wildcard src/geometry/*.cpp)
APP_SRCS := $(wildcard src/app/*.cpp)
LIB_OBJS := $(LIB_SRCS:src/%.cpp=$(OUT)/%.o)
APP_OBJS := $(APP_SRCS:src/%.cpp=$(OUT)/%.o)
TEST_OBJ := $(OUT)/tests/test_geometry.o
LIB      := $(OUT)/libgeometry.a
GEN      := $(OUT)/gen
VERSION_HPP := $(GEN)/version.hpp

CPPFLAGS += -Iinclude -I$(GEN) -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor

ifeq ($(MODE),debug)
  CXXFLAGS += -O0 -g3
else ifeq ($(MODE),asan)
  CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS  += -fsanitize=address,undefined
else
  CXXFLAGS += -O2
endif

.PHONY: all debug asan test run clean FORCE

all: $(OUT)/shapes $(OUT)/test_geometry

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

# The static library: an archive of object files. `ar rcs` = replace members,
# create the archive if needed, write a symbol index.
$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

# Libraries go AFTER the objects that use them: the linker scans left to right.
$(OUT)/shapes: $(APP_OBJS) $(LIB)
	$(CXX) $(LDFLAGS) $(APP_OBJS) -L$(OUT) -lgeometry $(LDLIBS) -o $@

$(OUT)/test_geometry: $(TEST_OBJ) $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

# One pattern rule for every directory; $(@D) is the target's directory.
$(OUT)/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT)/tests/%.o: tests/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

# main.cpp includes the generated header. The first build has no .d file yet,
# so this explicit dependency makes sure the header exists before compiling,
# even with make -j.
$(OUT)/app/main.o: $(VERSION_HPP)

# A generated header whose *timestamp* only changes when its *content* does.
# FORCE makes the recipe run every time; cmp keeps the old file if nothing
# changed, so main.o is not rebuilt for nothing.
VERSION := $(shell git describe --tags --always --dirty 2>/dev/null || echo unknown)
$(VERSION_HPP): FORCE
	@mkdir -p $(@D)
	@echo '#define SHAPES_VERSION "$(VERSION)"' > $@.tmp
	@if cmp -s $@.tmp $@; then rm $@.tmp; else mv $@.tmp $@; echo "generated $@ ($(VERSION))"; fi

FORCE:

test: all
	./$(OUT)/test_geometry
	./tests/cli.sh $(OUT)

run: $(OUT)/shapes
	./$(OUT)/shapes < tests/sample.txt

print-%:
	@echo '$* = $($*)'

clean:
	rm -rf build

-include $(wildcard $(OUT)/*/*.d)
