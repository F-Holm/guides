# Usage:
#   make                  release build  -> build/release/macrolab
#   make debug            debug build    -> build/debug/macrolab   (for gdb/lldb)
#   make asan             sanitizers     -> build/asan/macrolab
#   make run ARGS="..."   build and run
#   make CC=clang         use the LLVM toolchain instead of GCC
#   make clean
#   make LOG_LEVEL=0      compile-time log level (0 debug .. 3 error); run `make clean` first
#   make COLOR=1          colored log levels

TARGET   := macrolab
SRC_DIR  := src
INC_DIR  := include

MODE     ?= release
OUT      := build/$(MODE)

SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(SRCS:$(SRC_DIR)/%.c=$(OUT)/%.o)
DEPS     := $(OBJS:.o=.d)

CPPFLAGS += -I$(INC_DIR) -MMD -MP
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic
LDLIBS   +=

LOG_LEVEL ?= 1
CPPFLAGS += -DLOG_LEVEL=$(LOG_LEVEL)
ifeq ($(COLOR),1)
  CPPFLAGS += -DLOG_COLOR
endif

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
