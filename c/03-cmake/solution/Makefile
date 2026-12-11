# Builds the same artifacts as CMakeLists.txt: libstatslib.a, stats, test_stats.
#
#   make | make debug | make asan | make test | make clean | make CC=clang

MODE     ?= release
OUT      := build/$(MODE)

LIB      := $(OUT)/libstatslib.a
APP      := $(OUT)/stats
TEST     := $(OUT)/test_stats

LIB_OBJS := $(patsubst lib/%.c,$(OUT)/lib/%.o,$(wildcard lib/*.c))
APP_OBJS := $(OUT)/app/main.o
TEST_OBJS:= $(OUT)/tests/test_stats.o
DEPS     := $(LIB_OBJS:.o=.d) $(APP_OBJS:.o=.d) $(TEST_OBJS:.o=.d)

CPPFLAGS += -Iinclude -MMD -MP
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic
LDLIBS   += -lm
ARFLAGS  := rcs

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else
  CFLAGS  += -O2
endif

.PHONY: all debug asan test clean

all: $(APP) $(TEST)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

test: all
	./$(TEST)
	./$(APP) < tests/input.txt | diff -u tests/expected.txt -
	@echo "test: OK"

$(LIB): $(LIB_OBJS)
	$(AR) $(ARFLAGS) $@ $^

$(APP): $(APP_OBJS) $(LIB)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(TEST): $(TEST_OBJS) $(LIB)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

# One pattern rule for lib/, app/ and tests/: the directory is part of the stem.
$(OUT)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

clean:
	rm -rf build

-include $(DEPS)
