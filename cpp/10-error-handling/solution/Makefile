# Error handling: an INI parser with std::expected and exceptions (confcheck).
#
#   make | make debug | make asan | make test | make clean | make CXX=clang++
#   Outputs: build/<mode>/confcheck, build/<mode>/test_conf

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

LIB_OBJS := $(OUT)/src/conf.o
LIB      := $(OUT)/libconf_core.a

.PHONY: all debug asan tsan test clean

all: $(OUT)/confcheck $(OUT)/test_conf

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

tsan:
	@$(MAKE) --no-print-directory MODE=tsan

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/confcheck: $(OUT)/src/confcheck.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_conf: $(OUT)/tests/test_conf.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: all
	./$(OUT)/test_conf
	./tests/cli.sh $(OUT)

# The tests read the sample files in tests/configs.
$(OUT)/tests/test_conf.o: CPPFLAGS += -DCONFIG_DIR='"$(CURDIR)/tests/configs"'

clean:
	rm -rf build

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
