# 02 · Make

## Goals

- Write Makefiles from scratch and understand every line of them.
- Rebuild only what changed, including when a header changes.
- Support several build modes, parallel builds and standard targets.

## Why a build system?

Compiling by hand (exercise 01) does not scale. You have to remember every flag, and you either rebuild everything every time or keep track yourself of what changed. `make` reads a *Makefile* that describes **targets**, what they **depend on**, and the **recipe** that builds them. It compares file modification times and runs only the recipes that are out of date.

## Rules

```make
target: prerequisites
	recipe            # MUST be indented with a TAB, not spaces
```

```make
app: main.o greet.o
	cc main.o greet.o -o app

main.o: main.c greet.h
	cc -c main.c -o main.o

greet.o: greet.c greet.h
	cc -c greet.c -o greet.o
```

`make` builds the **first** target by default (`app`). If you `touch greet.h`, then `main.o`, `greet.o` and `app` are rebuilt. If you `touch main.c`, only `main.o` and `app` are.

Useful flags: `make -n` (dry run: print the commands without running them), `make -j8` (8 jobs in parallel), `make -B` (rebuild everything), `make --trace` (explain why each target is rebuilt).

## Variables

```make
CC      = cc                 # recursive: expanded every time it is used
CFLAGS := -Wall -Wextra      # simple: expanded once, here
PREFIX ?= /usr/local         # set only if not already set (environment or command line)
CFLAGS += -O2                # append
```

Use them with `$(NAME)`. Command-line assignments override the Makefile: `make CC=clang CFLAGS=-O0`. Use `+=` in the Makefile if you want users to be able to *add* flags through the environment (`CFLAGS=-Werror make`).

**Conventional names** that the built-in rules also use:

| Variable | Meaning |
|----------|---------|
| `CC` | C compiler |
| `CPPFLAGS` | preprocessor flags (`-I`, `-D`) |
| `CFLAGS` | compiler flags (`-O2`, `-Wall`, `-g`) |
| `LDFLAGS` | linker flags (`-L`, `-fsanitize=...`) |
| `LDLIBS` | libraries (`-lm`, `-lssl`) |

## Automatic variables

| Variable | Value |
|----------|-------|
| `$@` | the target |
| `$<` | the first prerequisite |
| `$^` | all prerequisites, without duplicates |
| `$?` | prerequisites newer than the target |
| `$*` | the stem matched by `%` |

```make
app: main.o greet.o
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@
```

## Pattern rules

One rule for every `.o`:

```make
%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
```

Make actually has this rule built in (an *implicit rule*), which is why a Makefile with just `app: main.o greet.o` already works. Write it explicitly when you want object files in another directory:

```make
build/%.o: src/%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@
```

## Functions

```make
SRCS := $(wildcard src/*.c)                  # src/main.c src/greet.c
OBJS := $(patsubst src/%.c,build/%.o,$(SRCS)) # build/main.o build/greet.o
OBJS := $(SRCS:src/%.c=build/%.o)            # same thing, shorter syntax
NAMES := $(notdir $(SRCS))                   # main.c greet.c
$(info Building $(words $(SRCS)) files)      # print while parsing
```

## Phony targets

Targets that are not files must be declared `.PHONY`. Otherwise a file named `clean` would stop `make clean` from ever running.

```make
.PHONY: all clean run test install

clean:
	rm -rf build
```

## Order-only prerequisites

The output directory must exist, but its timestamp changes every time a file is added to it. An order-only prerequisite (after `|`) must exist, but it never triggers a rebuild:

```make
build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build:
	mkdir -p $@
```

## Header dependencies, automatically

Listing every header by hand is error-prone. The compiler can write the list for you:

- `-MMD` writes `build/main.d` next to `build/main.o`, containing `build/main.o: src/main.c include/greet.h`.
- `-MP` adds an empty rule for each header, so deleting a header does not break the build.

```make
CPPFLAGS += -MMD -MP
DEPS := $(OBJS:.o=.d)
-include $(DEPS)       # the leading '-' ignores missing files (first build)
```

## Conditionals and build modes

```make
MODE ?= release
ifeq ($(MODE),debug)
  CFLAGS += -O0 -g3
else
  CFLAGS += -O2
endif
OUT := build/$(MODE)   # separate directories, so switching modes never mixes objects
```

`make MODE=debug` then builds into `build/debug/`.

## Target-specific variables

```make
test: CFLAGS += -DTESTING
```

## Standard targets

The GNU coding standards define names users expect: `all` (default), `clean`, `install`, `uninstall`, `check`/`test`. `install` should honor `PREFIX` and `DESTDIR` (used by packagers to install into a staging directory):

```make
PREFIX ?= /usr/local
install: all
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 755 build/app $(DESTDIR)$(PREFIX)/bin/app
```

## Debugging Makefiles

- `make -n`: show the commands without running them.
- `make --trace`: show why each target is rebuilt.
- `make -p`: print the whole database of rules and variables (long!).
- `$(info VAR=$(VAR))`, `$(warning ...)`, `$(error ...)`: print while parsing.

## Common pitfalls

- **Spaces instead of a tab** → `*** missing separator. Stop.`
- **Every recipe line runs in its own shell.** `cd dir` on one line has no effect on the next. Use `cd dir && cmd`, or `$(MAKE) -C dir`.
- **`$` in shell commands** must be written as `$$` (`for f in *.c; do echo $$f; done`).
- **Forgetting header dependencies** → stale objects and very confusing bugs. Use `-MMD -MP`.
- **Linking order**: `$(LDLIBS)` goes *after* the objects.

## Further reading

- GNU Make manual: <https://www.gnu.org/software/make/manual/make.html>
- `info make`, `make --help`
- Recursive Make Considered Harmful (Peter Miller), on why one Makefile per project usually beats one per directory
