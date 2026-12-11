# Usage:
#   make                  release build  -> build/release/kvparse
#   make debug            debug build    -> build/debug/kvparse   (for gdb/lldb)
#   make asan             sanitizers     -> build/asan/kvparse
#   make run ARGS="..."   build and run
#   make CC=clang         use the LLVM toolchain instead of GCC
#   make clean

TARGET   := kvparse
SRC_DIR  := src
INC_DIR  := include

MODE     ?= release
OUT      := build/$(MODE)

SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(SRCS:$(SRC_DIR)/%.c=$(OUT)/%.o)
DEPS     := $(OBJS:.o=.d)

CPPFLAGS += -I$(INC_DIR) -MMD -MP
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic -Wwrite-strings
LDLIBS   +=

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
	./$(OUT)/$(TARGET) --selftest
	./$(OUT)/$(TARGET) tests/sample.conf 2>/dev/null | diff -u tests/expected.txt -
	@echo "test: OK"
