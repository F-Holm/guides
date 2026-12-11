# chatd (a multi-room chat server over TLS with client certificates), chat
# (its client), and their tests.
#
#   make | make MODE=debug | make MODE=asan | make MODE=tsan | make test | make certs | make clean | make distclean
#   make CXX=clang++
#   Outputs: build/<mode>/{chatd,chat,test_chat}; test certificates in build/certs/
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
LDLIBS   := -lssl -lcrypto
# ASIO_NO_DEPRECATED: compile errors, instead of silence, for deprecated Asio APIs.
CPPFLAGS += -Iinclude -isystem $(ASIO_DIR)/include -DASIO_NO_DEPRECATED -MMD -MP

LIB_OBJS := $(OUT)/src/hub.o $(OUT)/src/tls.o $(OUT)/src/server.o
LIB      := $(OUT)/libchat.a
PROGRAMS := $(OUT)/chatd $(OUT)/chat $(OUT)/test_chat
CERTS    := build/certs

.PHONY: all test certs clean distclean

all: $(PROGRAMS)

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^

$(OUT)/chatd: $(OUT)/src/chatd.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/chat: $(OUT)/src/chat.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/test_chat: $(OUT)/tests/test_chat.o $(LIB)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

# Order-only prerequisite: fetch Asio before the first compilation, but do not
# rebuild everything when the directory's timestamp changes.
$(OUT)/%.o: %.cpp | $(ASIO_DIR)
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARNINGS) -c $< -o $@

$(ASIO_DIR):
	scripts/fetch-asio.sh third_party

# A private test PKI (scripts/make-certs.sh), made once.
certs: $(CERTS)/ca.pem
$(CERTS)/ca.pem:
	scripts/make-certs.sh $(CERTS)

test: all certs
	./$(OUT)/test_chat $(CERTS)
	./tests/cli.sh $(OUT) $(CERTS)

clean:
	rm -rf build

distclean: clean
	rm -rf third_party

-include $(shell find $(OUT) -name '*.d' 2>/dev/null)
