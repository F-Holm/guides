# Two programs sharing one networking module.
#
#   make | make debug | make asan | make CC=clang | make clean
#   Outputs: build/<mode>/server, build/<mode>/client

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -Iinclude -MMD -MP -D_POSIX_C_SOURCE=200809L
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else
  CFLAGS  += -O2
endif

COMMON   := $(OUT)/net.o
PROGRAMS := $(OUT)/server $(OUT)/client

.PHONY: all debug asan clean

all: $(PROGRAMS)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

# Each program is its main object plus the shared objects.
$(OUT)/%: $(OUT)/%.o $(COMMON)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf build

# Keep the objects: they are not temporary intermediates.
.SECONDARY:

-include $(wildcard $(OUT)/*.d)
