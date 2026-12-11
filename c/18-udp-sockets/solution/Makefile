# Two programs sharing the protocol module.
#
#   make | make debug | make asan | make test | make CC=clang | make clean
#   Outputs: build/<mode>/udpkv-server, build/<mode>/udpkv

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

COMMON   := $(OUT)/proto.o

.PHONY: all debug asan test clean

all: $(OUT)/udpkv-server $(OUT)/udpkv

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

test: all
	./tests/loss.sh $(OUT)

$(OUT)/udpkv-server: $(OUT)/server.o $(COMMON)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/udpkv: $(OUT)/client.o $(COMMON)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf build

-include $(wildcard $(OUT)/*.d)
