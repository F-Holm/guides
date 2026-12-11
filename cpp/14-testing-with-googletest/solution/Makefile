# shorty (a URL shortener library) and its GoogleTest/gMock unit tests.
#
#   make | make debug | make asan | make test | make coverage | make clean | make distclean | make CXX=clang++
#   Outputs: build/<mode>/shorty, build/<mode>/unit_tests
#
# GoogleTest is not installed system-wide here: the first build downloads the
# pinned release into third_party/ (scripts/fetch-googletest.sh) and compiles
# it from source, with the same compiler and flags as the tests. That avoids
# ABI mismatches between a prebuilt libgtest and your build mode.

MODE     ?= release
OUT      := build/$(MODE)

ifeq ($(MODE),debug)
  MODEFLAGS := -O0 -g3
else ifeq ($(MODE),asan)
  MODEFLAGS := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS   += -fsanitize=address,undefined
else ifeq ($(MODE),coverage)
  MODEFLAGS := -O0 -g --coverage
  LDFLAGS   += --coverage
else
  MODEFLAGS := -O2
endif

WARNINGS := -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor
CXXFLAGS += -std=c++23 $(MODEFLAGS) -pthread
LDFLAGS  += -pthread
CPPFLAGS += -Iinclude -MMD -MP

GTEST_DIR  := third_party/googletest
GTEST_SRC  := $(GTEST_DIR)/googletest/src/gtest-all.cc $(GTEST_DIR)/googlemock/src/gmock-all.cc \
              $(GTEST_DIR)/googlemock/src/gmock_main.cc
GTEST_INC  := -isystem $(GTEST_DIR)/googletest/include -isystem $(GTEST_DIR)/googlemock/include
GTEST_OBJS := $(patsubst $(GTEST_DIR)/%.cc,$(OUT)/gtest/%.o,$(GTEST_SRC))

LIB_OBJS  := $(OUT)/src/base62.o $(OUT)/src/url.o $(OUT)/src/shortener.o
LIB       := $(OUT)/libshorty.a
TEST_OBJS := $(OUT)/tests/test_base62.o $(OUT)/tests/test_url.o $(OUT)/tests/test_shortener.o

.PHONY: all debug asan test coverage clean distclean

all: $(OUT)/shorty $(OUT)/unit_tests

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/shorty: $(OUT)/src/shorty.o $(LIB)
	$(CXX) $(LDFLAGS) $^ -o $@

# gmock_main provides main(); gmock-all includes gtest's matchers.
$(OUT)/unit_tests: $(TEST_OBJS) $(LIB) $(GTEST_OBJS)
	$(CXX) $(LDFLAGS) $^ -o $@

$(OUT)/src/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARNINGS) -c $< -o $@

# -isystem: warnings from GoogleTest's headers are not ours to fix.
$(OUT)/tests/%.o: tests/%.cpp | $(GTEST_DIR)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(GTEST_INC) $(CXXFLAGS) $(WARNINGS) -c $< -o $@

# GoogleTest's own sources: compiled without our warning flags.
$(OUT)/gtest/%.o: $(GTEST_DIR)/%.cc | $(GTEST_DIR)
	@mkdir -p $(@D)
	$(CXX) $(GTEST_INC) -I$(GTEST_DIR)/googletest -I$(GTEST_DIR)/googlemock $(CXXFLAGS) -c $< -o $@

$(GTEST_SRC): | $(GTEST_DIR)
$(GTEST_DIR):
	scripts/fetch-googletest.sh third_party

test: all
	./$(OUT)/unit_tests
	./tests/cli.sh $(OUT)

# Line coverage of the library by the unit tests (GCC's gcov; with clang++, use
# llvm-cov gcov). -n: print the summary only, do not write .gcov files.
coverage:
	@$(MAKE) --no-print-directory MODE=coverage CXX=g++ all
	@find build/coverage -name '*.gcda' -delete
	./build/coverage/unit_tests --gtest_brief=1
	gcov -n -o build/coverage/src src/base62.cpp src/url.cpp src/shortener.cpp 2>/dev/null | grep -A1 "^File 'src/"

clean:
	rm -rf build

distclean: clean
	rm -rf third_party

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
