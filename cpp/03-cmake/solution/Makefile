# Builds the same artifacts as CMakeLists.txt (static library only): libgeometry.a,
# shapes and test_geometry. Packaging (install/export) is CMake's job here.
#
#   make | make debug | make asan | make test | make clean | make CXX=clang++

MODE     ?= release
OUT      := build/$(MODE)

# One source of truth for the version: the project() line of CMakeLists.txt.
# (No parentheses inside $(shell ...): make would count them as its own.)
VERSION  := $(shell grep -m1 -o 'geometry VERSION [0-9.]*' CMakeLists.txt | cut -d' ' -f3)
MAJOR    := $(word 1,$(subst ., ,$(VERSION)))
MINOR    := $(word 2,$(subst ., ,$(VERSION)))

LIB_OBJS := $(patsubst src/%.cpp,$(OUT)/%.o,$(wildcard src/geometry/*.cpp))
LIB      := $(OUT)/libgeometry.a
GEN      := $(OUT)/gen/geometry/version.hpp

CPPFLAGS += -Iinclude -I$(OUT)/gen -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor -fvisibility=hidden

ifeq ($(MODE),debug)
  CXXFLAGS += -O0 -g3
else ifeq ($(MODE),asan)
  CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS  += -fsanitize=address,undefined
else
  CXXFLAGS += -O2
endif

.PHONY: all debug asan test clean

all: $(OUT)/shapes $(OUT)/test_geometry

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/shapes: $(OUT)/apps/shapes.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_geometry: $(OUT)/tests/test_geometry.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT)/apps/%.o: apps/%.cpp $(GEN)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT)/tests/%.o: tests/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

# The same substitution configure_file() does.
$(GEN): include/geometry/version.hpp.in CMakeLists.txt
	@mkdir -p $(@D)
	sed -e 's/@PROJECT_VERSION@/$(VERSION)/' -e 's/@PROJECT_VERSION_MAJOR@/$(MAJOR)/' \
	    -e 's/@PROJECT_VERSION_MINOR@/$(MINOR)/' $< > $@

test: all
	./$(OUT)/test_geometry
	./tests/cli.sh $(OUT)

clean:
	rm -rf build build-cmake

-include $(wildcard $(OUT)/*/*.d)
