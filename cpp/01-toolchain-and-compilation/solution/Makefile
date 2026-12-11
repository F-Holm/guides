# Usage:
#   make                  release build -> build/release/{convert,c_client,features}
#   make debug | asan     -O0 -g3 build | AddressSanitizer + UBSan build
#   make CXX=clang++      use the LLVM toolchain instead of GCC
#   make stages           the intermediate files of each compilation stage
#   make symbols          mangled vs demangled symbol names
#   make link-with-cc     shows why C++ objects must be linked with the C++ driver
#   make test | clean

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -Iinclude -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic

ifeq ($(MODE),debug)
  CXXFLAGS += -O0 -g3
  CFLAGS   += -O0 -g3
else ifeq ($(MODE),asan)
  SAN      := -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  CXXFLAGS += $(SAN)
  CFLAGS   += $(SAN)
  LDFLAGS  += -fsanitize=address,undefined
else
  CXXFLAGS += -O2
  CFLAGS   += -O2
endif

PROGRAMS := $(OUT)/convert $(OUT)/c_client $(OUT)/features

.PHONY: all debug asan stages symbols link-with-cc test clean

all: $(PROGRAMS)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

# Always link C++ objects with $(CXX): it adds the C++ standard library and runtime.
# (c_client would happen to link with $(CC) too, because units.o calls nothing from
# libstdc++ at -O2. Do not rely on that: one std::string or exception changes it.)
$(OUT)/convert: $(OUT)/main.o $(OUT)/units.o $(OUT)/legacy.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/c_client: $(OUT)/c_client.o $(OUT)/units.o $(OUT)/legacy.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/features: $(OUT)/features.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.cpp | $(OUT)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

stages: | $(OUT)
	$(CXX) -Iinclude -std=c++23 -E src/units.cpp -o $(OUT)/units.ii   # 1. preprocess
	$(CXX) -Iinclude -std=c++23 -O2 -S src/units.cpp -o $(OUT)/units.s # 2. compile to assembly
	$(CXX) -c $(OUT)/units.s -o $(OUT)/units-from-asm.o                # 3. assemble
	@wc -l src/units.cpp $(OUT)/units.ii $(OUT)/units.s

symbols: $(OUT)/units.o
	@echo "--- nm (raw, mangled names):"
	@nm $(OUT)/units.o | grep -E ' [TW] ' | grep -E 'convert|symbol|parse|km_to'
	@echo "--- nm -C (demangled):"
	@nm -C $(OUT)/units.o | grep -E ' [TW] ' | grep -E 'convert|symbol|parse|km_to'

link-with-cc: $(OUT)/main.o $(OUT)/units.o $(OUT)/legacy.o
	-$(CC) $^ -o $(OUT)/convert-cc 2>&1 | grep -m3 'undefined reference'

test: all
	./tests/run.sh $(OUT)

clean:
	rm -rf build

-include $(wildcard $(OUT)/*.d)
