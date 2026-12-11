# A small library, a CLI on top of it, and its tests.
#
#   make              build/<mode>/semver and build/<mode>/test_semver
#   make test         unit tests + integration tests
#   make prove        the same, through the TAP harness `prove`
#   make coverage     line/branch coverage with gcov (+ an lcov HTML report if available)
#   make mutate       check that the unit tests catch deliberately injected bugs
#   make MODE=debug | MODE=asan | CC=clang | clean

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -Iinclude -MMD -MP
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
  LDFLAGS += -fsanitize=address,undefined
else ifeq ($(MODE),coverage)
  CFLAGS  += -O0 -g --coverage           # instrument: write .gcno now, .gcda when run
  LDFLAGS += --coverage
else
  CFLAGS  += -O2
endif

LIB      := $(OUT)/libsemver.a
PROGRAM  := $(OUT)/semver
TESTS    := $(OUT)/test_semver

.PHONY: all test prove coverage mutate clean

all: $(PROGRAM) $(TESTS)

$(LIB): $(OUT)/semver.o
	$(AR) rcs $@ $^

$(PROGRAM): $(OUT)/main.o $(LIB)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(TESTS): $(OUT)/test_semver.o $(LIB)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/test_%.o: tests/test_%.c | $(OUT)
	$(CC) $(CPPFLAGS) -Itests $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

test: all
	./$(TESTS)
	./tests/cli_test.sh $(PROGRAM)

prove: all
	prove -v --exec '' ./$(TESTS)
	prove -v --exec bash tests/cli_test.sh :: $(PROGRAM)

coverage:
	@rm -f build/coverage/*.gcda
	@$(MAKE) --no-print-directory MODE=coverage test > /dev/null
	@cd build/coverage && gcov -b -n -o . ../../src/semver.c | sed -n '1,6p'
	@if command -v lcov > /dev/null && command -v genhtml > /dev/null; then \
	    lcov --quiet --capture --directory build/coverage --output-file build/coverage/coverage.info \
	        --include '*/src/*' --rc branch_coverage=1 && \
	    genhtml --quiet --branch-coverage build/coverage/coverage.info --output-directory build/coverage/html && \
	    echo "HTML report: build/coverage/html/index.html"; \
	fi

mutate:
	./tests/mutate.sh $(CC)

clean:
	rm -rf build

.SECONDARY:

-include $(wildcard $(OUT)/*.d)
