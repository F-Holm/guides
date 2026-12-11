# The vendoring approach: no package manager, the dependencies' sources are
# downloaded (pinned and hash-checked) by scripts/vendor.sh into third_party/,
# and fmt's two source files are compiled into the build like our own.
#
#   make | make debug | make asan | make test | make clean | make distclean | make CXX=clang++

MODE     ?= release
OUT      := build/$(MODE)
TP       := third_party
STAMP    := $(TP)/.stamp

FMT_SRCS := $(TP)/fmt-12.2.1/src/format.cc $(TP)/fmt-12.2.1/src/os.cc
FMT_OBJS := $(OUT)/fmt/format.o $(OUT)/fmt/os.o

# -isystem: warnings in third-party headers are not ours to fix.
CPPFLAGS += -Isrc -isystem $(TP)/fmt-12.2.1/include -isystem $(TP)/json/include \
            -isystem $(TP)/CLI11-2.7.2/include -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic

ifeq ($(MODE),debug)
  CXXFLAGS += -O0 -g3
else ifeq ($(MODE),asan)
  CXXFLAGS += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS  += -fsanitize=address,undefined
else
  CXXFLAGS += -O2
endif

.PHONY: all debug asan vendor test clean distclean

all: $(OUT)/jsonstat $(OUT)/test_stats

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

vendor: $(STAMP)

$(STAMP): scripts/vendor.sh
	./scripts/vendor.sh $(TP)

$(OUT)/libfmt.a: $(FMT_OBJS)
	$(AR) rcs $@ $^

$(OUT)/jsonstat: $(OUT)/main.o $(OUT)/stats.o $(OUT)/libfmt.a
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_stats: $(OUT)/test_stats.o $(OUT)/stats.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

# Every object needs the vendored headers: an order-only prerequisite (after |)
# means "must exist first", without rebuilding when the stamp's time changes.
$(OUT)/%.o: src/%.cpp | $(STAMP)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT)/test_stats.o: tests/test_stats.cpp | $(STAMP)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT)/fmt/%.o: $(TP)/fmt-12.2.1/src/%.cc | $(STAMP)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(FMT_SRCS): $(STAMP)

test: all
	./$(OUT)/test_stats
	./tests/cli.sh $(OUT)

clean:
	rm -rf build build-cmake build-conan CMakeUserPresets.json

distclean: clean
	rm -rf $(TP)

-include $(wildcard $(OUT)/*.d $(OUT)/*/*.d)
