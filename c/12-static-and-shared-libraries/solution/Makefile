# libtextkit: static + versioned shared library, two apps and two plugins.
#
#   make                         everything under build/
#   make install PREFIX=/tmp/tk  bin/ lib/ include/ layout
#   make CC=clang
#   make clean
#
# Linux/ELF only (soname, $ORIGIN rpath).

VERSION  := 1.0.0
SOMAJOR  := 1
SONAME   := libtextkit.so.$(SOMAJOR)

B        := build
PREFIX   ?= /usr/local

CPPFLAGS += -Iinclude -MMD -MP
CFLAGS   += -std=c17 -Wall -Wextra -Wpedantic -O2 -g
PIC      := -fPIC -fvisibility=hidden
LDLIBS   += -ldl

LIB_OBJS := $(B)/obj/lib/textkit.o
APP_OBJ  := $(B)/obj/app/main.o
STATIC   := $(B)/lib/libtextkit.a
SHARED   := $(B)/lib/libtextkit.so.$(VERSION)
APPS     := $(B)/bin/textapp $(B)/bin/textapp-static
PLUGINS  := $(B)/plugins/upper.so $(B)/plugins/rot13.so

.PHONY: all install clean

all: $(STATIC) $(SHARED) $(APPS) $(PLUGINS)

# --- objects -------------------------------------------------------------------
$(B)/obj/lib/%.o: lib/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PIC) -c $< -o $@

$(B)/obj/app/%.o: app/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(B)/obj/plugins/%.o: plugins/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PIC) -c $< -o $@

# --- libraries -----------------------------------------------------------------
$(STATIC): $(LIB_OBJS)
	@mkdir -p $(@D)
	$(AR) rcs $@ $^

$(SHARED): $(LIB_OBJS)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) -shared -Wl,-soname,$(SONAME) $^ -o $@
	ln -sf libtextkit.so.$(VERSION) $(B)/lib/$(SONAME)
	ln -sf $(SONAME) $(B)/lib/libtextkit.so

# --- programs ------------------------------------------------------------------
# '$$ORIGIN': make turns $$ into $, the quotes stop the shell from expanding it.
$(B)/bin/textapp: $(APP_OBJ) $(SHARED)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) $(APP_OBJ) -L$(B)/lib -ltextkit -Wl,-rpath,'$$ORIGIN/../lib' $(LDLIBS) -o $@

# Naming the .a file directly avoids -ltextkit picking the .so.
$(B)/bin/textapp-static: $(APP_OBJ) $(STATIC)
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) $(APP_OBJ) $(STATIC) $(LDLIBS) -o $@

$(B)/plugins/%.so: $(B)/obj/plugins/%.o
	@mkdir -p $(@D)
	$(CC) $(LDFLAGS) -shared $< -o $@

# --- install -------------------------------------------------------------------
install: all
	install -d $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/lib/textkit $(DESTDIR)$(PREFIX)/include
	install -m 755 $(APPS) $(DESTDIR)$(PREFIX)/bin/
	install -m 644 $(STATIC) $(DESTDIR)$(PREFIX)/lib/
	install -m 755 $(SHARED) $(DESTDIR)$(PREFIX)/lib/
	cp -P $(B)/lib/$(SONAME) $(B)/lib/libtextkit.so $(DESTDIR)$(PREFIX)/lib/
	install -m 755 $(PLUGINS) $(DESTDIR)$(PREFIX)/lib/textkit/
	install -m 644 include/textkit.h include/plugin.h $(DESTDIR)$(PREFIX)/include/

clean:
	rm -rf $(B)

-include $(shell find $(B) -name '*.d' 2>/dev/null)
