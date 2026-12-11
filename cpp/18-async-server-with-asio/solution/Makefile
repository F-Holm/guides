# kvasync (an asynchronous key-value server), kvbench (a load generator),
# tick (an io_context demo), and their tests.
#
#   make | make MODE=debug | make MODE=asan | make MODE=tsan | make test | make clean | make distclean
#   make CXX=clang++
#   Outputs: build/<mode>/{kvasync,kvbench,tick,test_async}
#
# Asio is header-only. The first build downloads the pinned release into
# third_party/ (scripts/fetch-asio.sh); its headers are included with -isystem,
# so that their warnings are not reported as ours.

MODE ?= release
OUT  := build/$(MODE)

ifeq ($(MODE),debug)
  MODEFLAGS := -O0 -g3
else ifeq ($(MODE),asan)
  MODEFLAGS := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS   += -fsanitize=address,undefined
else ifeq ($(MODE),tsan)
  MODEFLAGS := -O1 -g -fsanitize=thread
  LDFLAGS   += -fsanitize=thread
else
  MODEFLAGS := -O2
endif

ASIO_DIR := third_party/asio
WARNINGS := -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor
CXXFLAGS += -std=c++23 $(MODEFLAGS) -pthread
LDFLAGS  += -pthread
# ASIO_NO_DEPRECATED: compile errors, instead of silence, for deprecated Asio APIs.
CPPFLAGS += -Iinclude -isystem $(ASIO_DIR)/include -DASIO_NO_DEPRECATED -MMD -MP

LIB_OBJS := $(OUT)/src/kv.o $(OUT)/src/server.o $(OUT)/src/bench.o
LIB      := $(OUT)/libkvasync.a
PROGRAMS := $(OUT)/kvasync $(OUT)/kvbench $(OUT)/tick $(OUT)/test_async

.PHONY: all test clean distclean

all: $(PROGRAMS)

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/kvasync: $(OUT)/src/kvasync.o $(LIB)
	$(CXX) $(LDFLAGS) $^ -o $@

$(OUT)/kvbench: $(OUT)/src/kvbench.o $(LIB)
	$(CXX) $(LDFLAGS) $^ -o $@

$(OUT)/tick: $(OUT)/src/tick.o
	$(CXX) $(LDFLAGS) $^ -o $@

$(OUT)/test_async: $(OUT)/tests/test_async.o $(LIB)
	$(CXX) $(LDFLAGS) $^ -o $@

# Order-only prerequisite: fetch Asio before the first compilation, but do not
# rebuild everything when the directory's timestamp changes.
$(OUT)/%.o: %.cpp | $(ASIO_DIR)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARNINGS) -c $< -o $@

$(ASIO_DIR):
	scripts/fetch-asio.sh third_party

test: all
	./$(OUT)/test_async
	./tests/cli.sh $(OUT)

clean:
	rm -rf build

distclean: clean
	rm -rf third_party

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
