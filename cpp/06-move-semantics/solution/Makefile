# Move semantics experiments (movelab) and a minimal vector (Vec<T>), header-only.
#
#   make | make debug | make asan | make test | make clean | make CXX=clang++
#   Outputs: build/<mode>/movelab, build/<mode>/test_vec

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

.PHONY: all debug asan tsan test clean

all: $(OUT)/movelab $(OUT)/test_vec

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

tsan:
	@$(MAKE) --no-print-directory MODE=tsan

$(OUT)/movelab: $(OUT)/src/movelab.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_vec: $(OUT)/tests/test_vec.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: all
	./$(OUT)/test_vec

clean:
	rm -rf build

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
