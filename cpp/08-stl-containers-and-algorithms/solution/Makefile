# logstat (access log statistics with STL containers and algorithms) and lookup_bench.
#
#   make | make debug | make asan | make test | make clean | make CXX=clang++
#   Outputs: build/<mode>/logstat, build/<mode>/lookup_bench, build/<mode>/test_logstat

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -Iinclude -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor

ifeq ($(MODE),debug)
  CXXFLAGS += -O0 -g3
else ifeq ($(MODE),asan)
  CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS  += -fsanitize=address,undefined
else ifeq ($(MODE),tsan)
  CXXFLAGS += -O1 -g -fsanitize=thread
  LDFLAGS  += -fsanitize=thread
else
  CXXFLAGS += -O2
endif

LIB_OBJS := $(OUT)/src/logstat.o
LIB      := $(OUT)/liblogstat_core.a

.PHONY: all debug asan tsan test clean

all: $(OUT)/logstat $(OUT)/lookup_bench $(OUT)/test_logstat

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

tsan:
	@$(MAKE) --no-print-directory MODE=tsan

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/logstat: $(OUT)/src/main.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/lookup_bench: $(OUT)/src/lookup_bench.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_logstat: $(OUT)/tests/test_logstat.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: all
	./$(OUT)/test_logstat
	./tests/cli.sh $(OUT)

clean:
	rm -rf build

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
