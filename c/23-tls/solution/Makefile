# A TLS echo server and a verifying TLS client sharing two small modules.
#
#   make | make debug | make asan | make CC=clang | make test | make certs | make clean
#   Outputs: build/<mode>/tls-server, build/<mode>/tls-client

MODE     ?= release
OUT      := build/$(MODE)

CPPFLAGS += -Iinclude -MMD -MP -D_POSIX_C_SOURCE=200809L $(shell pkg-config --cflags openssl)
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic
LDLIBS   += $(shell pkg-config --libs openssl)

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else
  CFLAGS  += -O2
endif

COMMON   := $(OUT)/net.o $(OUT)/tlsutil.o
PROGRAMS := $(OUT)/tls-server $(OUT)/tls-client

.PHONY: all debug asan test certs clean

all: $(PROGRAMS)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

test: all
	./tests/tls_test.sh $(OUT)

# Test certificates for manual experiments (ignored by git).
certs:
	./tests/gen-certs.sh certs

$(OUT)/%: $(OUT)/%.o $(COMMON)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf build certs

.SECONDARY:

-include $(wildcard $(OUT)/*.d)
