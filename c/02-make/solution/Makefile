# stats: a production-style Makefile.
#
#   make                       release build  -> build/release/stats
#   make debug | make asan     other modes    -> build/debug/, build/asan/
#   make test                  compare the output with tests/expected.txt
#   make install PREFIX=... DESTDIR=...
#   make CC=clang              LLVM toolchain
#   make help

TARGET   := stats
SRC_DIR  := src
INC_DIR  := include
TEST_DIR := tests

MODE     ?= release
OUT      := build/$(MODE)
BIN      := $(OUT)/$(TARGET)

PREFIX   ?= /usr/local
BINDIR   := $(PREFIX)/bin

SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(SRCS:$(SRC_DIR)/%.c=$(OUT)/%.o)
DEPS     := $(OBJS:.o=.d)

# '+=' so that values from the environment (e.g. CFLAGS=-Werror) are kept.
CPPFLAGS += -I$(INC_DIR) -MMD -MP
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic
LDLIBS   += -lm

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else ifeq ($(MODE),release)
  CFLAGS  += -O2
else
  $(error Unknown MODE '$(MODE)': use release, debug or asan)
endif

.PHONY: all debug asan run test install uninstall clean help

all: $(BIN)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

run: $(BIN)
	./$(BIN) $(ARGS)

test: $(BIN)
	./$(BIN) < $(TEST_DIR)/input.txt | diff -u $(TEST_DIR)/expected.txt -
	@echo "test: OK"

install: $(BIN)
	install -d $(DESTDIR)$(BINDIR)
	install -m 755 $(BIN) $(DESTDIR)$(BINDIR)/$(TARGET)

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/$(TARGET)

clean:
	rm -rf build

help:
	@echo "Targets: all (default), debug, asan, run, test, install, uninstall, clean"
	@echo "Variables: MODE=release|debug|asan CC=... PREFIX=$(PREFIX) DESTDIR=..."

$(BIN): $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: $(SRC_DIR)/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

-include $(DEPS)
