# Buggy programs to debug. Debug builds are the default here.
#
#   make              -> build/debug/<program>    (-O0 -g3: best for debugging)
#   make release      -> build/release/<program>  (-O2 -g: what "optimized out" looks like)
#   make CC=clang     use the LLVM toolchain (pair it with lldb)
#   make clean

MODE     ?= debug
OUT      := build/$(MODE)

CPPFLAGS += -MMD -MP -D_POSIX_C_SOURCE=200809L
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic -pthread
LDFLAGS  += -pthread

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else
  CFLAGS  += -O2 -g
endif

PROGRAMS := $(patsubst src/%.c,$(OUT)/%,$(wildcard src/*.c))

.PHONY: all debug release clean

all: $(PROGRAMS)

debug:
	@$(MAKE) --no-print-directory MODE=debug

release:
	@$(MAKE) --no-print-directory MODE=release

$(OUT)/%: $(OUT)/%.o
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf build core core.*

.SECONDARY:

-include $(wildcard $(OUT)/*.d)
