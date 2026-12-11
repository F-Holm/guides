# The fixed programs, with the same tool targets as ../starter, plus:
#
#   make test                 the fixed programs work, in every build, and no tool reports anything
#   make matrix               every tool against ../starter (must find the documented bugs)
#
#   make                      plain -O0 -g build in build/plain/   (for valgrind)
#   make SAN=address          ASan + LSan            build/address/
#   make SAN=undefined        UBSan                  build/undefined/
#   make SAN=thread           TSan                   build/thread/
#   make SAN=libdebug         libstdc++ debug mode   build/libdebug/   (-D_GLIBCXX_DEBUG)
#   make SAN=release          -O2, no checks         build/release/    (what users run)
#   make warnings             g++ and clang++ with extra warnings, nothing is run
#   make scan                 clang static analyzer (--analyze)
#   make tidy                 clang-tidy (checks in .clang-tidy)
#   make cppcheck             cppcheck
#   make CXX=clang++          any of the above with clang++
#   make clean

SAN      ?=
OUT      := build/$(if $(SAN),$(SAN),plain)

CPPFLAGS += -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -g
WARN     := -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wnon-virtual-dtor

ifeq ($(SAN),)
  CXXFLAGS += -O0
else ifeq ($(SAN),release)
  CXXFLAGS += -O2
else ifeq ($(SAN),libdebug)
  # Checked iterators and containers: every operator[] and iterator use is
  # validated. Changes the ABI: everything must be built with it.
  CXXFLAGS += -O1 -D_GLIBCXX_DEBUG
else
  # -O1 keeps sanitized code reasonably fast; frame pointers give good stack traces.
  CXXFLAGS += -O1 -fsanitize=$(SAN) -fno-omit-frame-pointer
  LDFLAGS  += -fsanitize=$(SAN)
endif
ifeq ($(SAN),undefined)
  CXXFLAGS += -fno-sanitize-recover=all    # stop at the first error instead of continuing
endif

SOURCES  := $(wildcard src/*.cpp)
PROGRAMS := $(patsubst src/%.cpp,$(OUT)/%,$(SOURCES))

.PHONY: all warnings scan tidy cppcheck test matrix clean

all: $(PROGRAMS)

$(OUT)/%: $(OUT)/%.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.cpp | $(OUT)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

# --- static checks: the code is examined, never run ----------------------------
# -O2: some GCC warnings (-Wmaybe-uninitialized, -Wdangling-pointer) need the optimizer's data flow.
warnings:
	@for f in $(SOURCES); do g++ -std=c++23 -O2 $(WARN) -c $$f -o /dev/null; \
	    clang++ -std=c++23 $(WARN) -fsyntax-only $$f; done

scan:
	@for f in $(SOURCES); do clang++ -std=c++23 --analyze -Xclang -analyzer-output=text $$f -o /dev/null; done

tidy:
	clang-tidy --quiet $(SOURCES) -- -std=c++23

cppcheck:
	cppcheck --language=c++ --std=c++20 --enable=warning,performance,portability --inline-suppr --quiet \
	    --error-exitcode=1 --check-level=exhaustive src

# --- checks ----------------------------------------------------------------------
test:
	@for san in "" address undefined thread libdebug release; do \
	    $(MAKE) -s --no-print-directory SAN=$$san && ./tests/run.sh build/$${san:-plain} > /dev/null \
	    || { echo "FAIL: SAN=$$san"; exit 1; }; echo "ok   behavior with SAN=$${san:-plain}"; done
	./tests/tools.sh . --expect-clean

matrix:
	./tests/tools.sh ../starter --expect tests/expected-starter.txt

clean:
	rm -rf build

.SECONDARY:

-include $(wildcard $(OUT)/*.d)
