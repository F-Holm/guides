# dupfind: finds duplicate files with std::filesystem and binary streams.
#
#   make | make debug | make asan | make test | make clean | make CXX=clang++
#   Outputs: build/<mode>/dupfind, build/<mode>/test_dup

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -Iinclude -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor

ifeq ($(MODE),debug)
  CXXFLAGS += -O0 -g3
else ifeq ($(MODE),asan)
  CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS  += -fsanitize=address,undefined
else ifeq ($(MODE),tsan)
  CXXFLAGS += -O1 -g -fsanitize=thread
  LDFLAGS  += -fsanitize=thread
else
  CXXFLAGS += -O2
endif

LIB_OBJS := $(OUT)/src/dedup.o
LIB      := $(OUT)/libdedup_core.a

.PHONY: all debug asan tsan test clean

all: $(OUT)/dupfind $(OUT)/test_dup

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

tsan:
	@$(MAKE) --no-print-directory MODE=tsan

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/dupfind: $(OUT)/src/dupfind.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_dup: $(OUT)/tests/test_dup.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: all
	./$(OUT)/test_dup
	./tests/cli.sh $(OUT)

clean:
	rm -rf build

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
