# digest: system dependencies through pkg-config, cJSON downloaded and verified.
#
#   make | make debug | make asan | make CC=clang
#   make clean       remove build/
#   make distclean   also remove the downloaded third_party/

TARGET   := digest
MODE     ?= release
OUT      := build/$(MODE)

# --- system dependencies via pkg-config ------------------------------------------
PKGS     := zlib libcrypto

ifeq ($(filter clean distclean,$(MAKECMDGOALS)),)
  ifneq ($(shell pkg-config --exists '$(PKGS)' && echo ok),ok)
    $(error pkg-config cannot find: $(PKGS). \
      Debian/Ubuntu: sudo apt install pkg-config zlib1g-dev libssl-dev. \
      Fedora: sudo dnf install pkgconf-pkg-config zlib-devel openssl-devel)
  endif
  ifneq ($(shell pkg-config --atleast-version=3.0 libcrypto && echo ok),ok)
    $(error OpenSSL >= 3.0 is required, found $(shell pkg-config --modversion libcrypto))
  endif
endif

PKG_CFLAGS := $(shell pkg-config --cflags $(PKGS) 2>/dev/null)
PKG_LIBS   := $(shell pkg-config --libs $(PKGS) 2>/dev/null)

# --- cJSON: pinned version, verified hash -----------------------------------------
CJSON_VERSION := 1.7.18
CJSON_SHA256  := 3aa806844a03442c00769b83e99970be70fbef03735ff898f4811dd03b9f5ee5
CJSON_URL     := https://github.com/DaveGamble/cJSON/archive/refs/tags/v$(CJSON_VERSION).tar.gz
CJSON_DIR     := third_party/cJSON-$(CJSON_VERSION)
CJSON_TARBALL := third_party/cJSON-$(CJSON_VERSION).tar.gz
# macOS has no sha256sum: make SHA256SUM="shasum -a 256"
SHA256SUM     ?= sha256sum

# --- flags -------------------------------------------------------------------------
CPPFLAGS += -Iinclude -I$(CJSON_DIR) $(PKG_CFLAGS) -MMD -MP
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic
LDLIBS   += $(PKG_LIBS) -lm

ifeq ($(MODE),debug)
  CFLAGS  += -O0 -g3
else ifeq ($(MODE),asan)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LDFLAGS += -fsanitize=address,undefined
else
  CFLAGS  += -O2
endif

OBJS := $(OUT)/main.o $(OUT)/digest.o $(OUT)/cJSON.o

.PHONY: all debug asan clean distclean

all: $(OUT)/$(TARGET)

debug:
	@$(MAKE) --no-print-directory MODE=debug

asan:
	@$(MAKE) --no-print-directory MODE=asan

$(OUT)/$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

CJSON_STAMP := $(CJSON_DIR)/.verified

# Our sources need cJSON.h to exist: order-only dependency on the download.
$(OUT)/%.o: src/%.c | $(OUT) $(CJSON_STAMP)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# Third-party code: same flags, but its warnings are not ours to fix.
$(OUT)/cJSON.o: $(CJSON_STAMP) | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -w -c $(CJSON_DIR)/cJSON.c -o $@

# Download, verify, and only then extract. A failed check leaves nothing behind.
# The stamp file records success (portable, unlike GNU make 4.3's grouped targets).
$(CJSON_STAMP):
	mkdir -p third_party
	curl -fsSL -o $(CJSON_TARBALL).part $(CJSON_URL)
	echo "$(CJSON_SHA256)  $(CJSON_TARBALL).part" | $(SHA256SUM) -c - || { rm -f $(CJSON_TARBALL).part; exit 1; }
	mv $(CJSON_TARBALL).part $(CJSON_TARBALL)
	tar -xzf $(CJSON_TARBALL) -C third_party
	touch $@

$(OUT):
	mkdir -p $@

clean:
	rm -rf build

distclean: clean
	rm -rf third_party

-include $(OBJS:.o=.d)
