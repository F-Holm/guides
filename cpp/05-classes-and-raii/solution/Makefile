# RAII wrappers (UniqueFd, MappedFile, TempDir, ScopeExit, Buffer) and wcmap.
#
#   make | make debug | make asan | make test | make clean | make CXX=clang++
#   Outputs: build/<mode>/wcmap, build/<mode>/test_raii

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

LIB_OBJS := $(OUT)/src/unique_fd.o $(OUT)/src/mapped_file.o $(OUT)/src/temp_dir.o $(OUT)/src/buffer.o
LIB      := $(OUT)/libraii.a

.PHONY: all debug asan tsan test clean

all: $(OUT)/wcmap $(OUT)/test_raii

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

tsan:
	@$(MAKE) --no-print-directory MODE=tsan

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/wcmap: $(OUT)/src/main.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_raii: $(OUT)/tests/test_raii.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: all
	./$(OUT)/test_raii
	./tests/cli.sh $(OUT)

clean:
	rm -rf build

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
