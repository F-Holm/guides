# Usage:
#   make                  release build  -> build/release/vault
#   make debug            debug build    -> build/debug/vault   (for gdb/lldb)
#   make asan             sanitizers     -> build/asan/vault
#   make run ARGS="..."   build and run
#   make CC=clang         use the LLVM toolchain instead of GCC
#   make clean

TARGET   := vault
SRC_DIR  := src
INC_DIR  := include

MODE     ?= release
OUT      := build/$(MODE)

SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(SRCS:$(SRC_DIR)/%.c=$(OUT)/%.o)
DEPS     := $(OBJS:.o=.d)

CPPFLAGS += -I$(INC_DIR) -MMD -MP -D_POSIX_C_SOURCE=200809L $(shell pkg-config --cflags libcrypto)
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic
LDLIBS   += $(shell pkg-config --libs libcrypto)

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else
  CFLAGS  += -O2
endif

.PHONY: all debug asan run clean

all: $(OUT)/$(TARGET)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

run: all
	./$(OUT)/$(TARGET) $(ARGS)

$(OUT)/$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: $(SRC_DIR)/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf build

-include $(DEPS)

.PHONY: test
test: all
	./tests/crypto_test.sh $(OUT)/$(TARGET)
