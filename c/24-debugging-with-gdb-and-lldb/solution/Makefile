# The fixed programs, plus the recorded debugging sessions.
#
#   make | make debug | make asan | make CC=clang | make clean
#   make test        the fixed programs behave correctly
#   make sessions    replay every gdb and lldb session against ../starter (batch mode)

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -MMD -MP -D_POSIX_C_SOURCE=200809L
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic -pthread
LDFLAGS  += -pthread

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else
  CFLAGS  += -O2
endif

PROGRAMS := $(patsubst src/%.c,$(OUT)/%,$(wildcard src/*.c))

.PHONY: all debug asan test sessions clean

all: $(PROGRAMS)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

test: all
	./tests/run.sh $(OUT)

sessions:
	./sessions/run.sh

$(OUT)/%: $(OUT)/%.o
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf build

.SECONDARY:

-include $(wildcard $(OUT)/*.d)
