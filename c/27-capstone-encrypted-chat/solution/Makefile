# securechatd (server) and securechat (client), sharing net.c and tls.c.
#
#   make | make debug | make asan | make CC=clang | make test | make certs | make clean
#   Outputs: build/<mode>/securechatd, build/<mode>/securechat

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

COMMON := $(OUT)/net.o $(OUT)/tls.o

.PHONY: all debug asan test certs clean

all: $(OUT)/securechatd $(OUT)/securechat

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

$(OUT)/securechatd: $(OUT)/server.o $(OUT)/chat.o $(COMMON)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/securechat: $(OUT)/client.o $(COMMON)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/%.o: src/%.c | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@

test: all
	./tests/chat_test.sh $(OUT)

# Certificates for manual experiments (ignored by git).
certs:
	./tests/gen-certs.sh certs

clean:
	rm -rf build certs

-include $(wildcard $(OUT)/*.d)
