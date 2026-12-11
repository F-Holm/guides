# RAII wrappers for OpenSSL 3 (hashing, HMAC, PBKDF2, AES-256-GCM, Ed25519) and the cryptool CLI.
#
#   make | make debug | make asan | make test | make clean | make CXX=clang++
#   Outputs: build/<mode>/cryptool, build/<mode>/test_ossl

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -Iinclude -MMD -MP
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wnon-virtual-dtor
CPPFLAGS += $(shell pkg-config --cflags openssl)
LDLIBS   += $(shell pkg-config --libs openssl)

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

LIB_OBJS := $(OUT)/src/core.o $(OUT)/src/digest.o $(OUT)/src/aead.o $(OUT)/src/ed25519.o
LIB      := $(OUT)/libossl.a

.PHONY: all debug asan tsan test clean

all: $(OUT)/cryptool $(OUT)/test_ossl

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

tsan:
	@$(MAKE) --no-print-directory MODE=tsan

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/cryptool: $(OUT)/src/cryptool.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_ossl: $(OUT)/tests/test_ossl.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

test: all
	./$(OUT)/test_ossl
	./tests/cli.sh $(OUT)

clean:
	rm -rf build

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
