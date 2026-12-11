# The fixed programs, with the same tool targets as ../starter, plus:
#
#   make test                 the fixed programs work, and no tool reports anything
#   make matrix               every tool against ../starter (must find the bugs)
#
#   make                      plain -O0 -g build in build/plain/   (for valgrind)
#   make SAN=address          ASan + LSan            build/address/
#   make SAN=undefined        UBSan                  build/undefined/
#   make SAN=thread           TSan                   build/thread/
#   make SAN=memory           MSan (clang only)      build/memory/
#   make analyze              gcc -fanalyzer         (static: nothing is run)
#   make scan                 clang --analyze
#   make tidy                 clang-tidy (checks in .clang-tidy)
#   make cppcheck             cppcheck
#   make clean

SAN      ?=
OUT      := build/$(if $(SAN),$(SAN),plain)

CPPFLAGS += -MMD -MP -D_POSIX_C_SOURCE=200809L
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic -pthread -g
LDFLAGS  += -pthread

ifeq ($(SAN),)
  CFLAGS  += -O0
else
  # -O1 keeps sanitized code reasonably fast; frame pointers give good stack traces.
  # Some distributions (Ubuntu) enable _FORTIFY_SOURCE by default when optimizing;
  # its checks abort before the sanitizer can print its (much better) report.
  CPPFLAGS += -U_FORTIFY_SOURCE
  CFLAGS  += -O1 -fno-omit-frame-pointer -fsanitize=$(SAN)
  LDFLAGS += -fsanitize=$(SAN)
endif
ifeq ($(SAN),undefined)
  CFLAGS  += -fno-sanitize-recover=all    # stop at the first error instead of continuing
endif
ifeq ($(SAN),memory)
  CC      := clang                        # MSan exists only in clang
  # -O0 here: at -O1 clang turns some branches on uninitialized values into
  # branchless code, so MSan reports a later line and loses the origin.
  CFLAGS  += -O0 -fsanitize-memory-track-origins=2
endif

SOURCES  := $(wildcard src/*.c)
PROGRAMS := $(patsubst src/%.c,$(OUT)/%,$(SOURCES))

.PHONY: all analyze scan tidy cppcheck test matrix clean

all: $(PROGRAMS)

$(OUT)/%: $(OUT)/%.o
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

# --- static analysis: the code is examined, never run --------------------------
analyze:
	@for f in $(SOURCES); do gcc -std=c17 -D_POSIX_C_SOURCE=200809L -fanalyzer -c $$f -o /dev/null; done

scan:
	@for f in $(SOURCES); do clang -std=c17 -D_POSIX_C_SOURCE=200809L --analyze \
	    -Xclang -analyzer-output=text $$f -o /dev/null; done

tidy:
	clang-tidy --quiet $(SOURCES) -- -std=c17 -D_POSIX_C_SOURCE=200809L

cppcheck:
	cppcheck --enable=warning,performance,portability --inline-suppr --quiet \
	    --error-exitcode=1 --check-level=exhaustive -D_POSIX_C_SOURCE=200809L src

test: all
	./tests/run.sh $(OUT)
	./tests/tools.sh . --expect-clean

matrix:
	./tests/tools.sh ../starter --expect tests/expected-starter.txt

clean:
	rm -rf build

.SECONDARY:

-include $(wildcard $(OUT)/*.d)
