# 02 · Make for C++ projects

## Goals

- Use make's C++ conventions (`CXX`, `CXXFLAGS`) and pattern rules over a source **tree**.
- Build and link a **static library**, in the right link order.
- Keep header dependencies exact with `-MMD -MP`, and make parallel builds (`make -j`) safe.
- Generate a header during the build without causing needless rebuilds.
- Debug a Makefile.

The basics (rules, prerequisites, variables, automatic variables, `.PHONY`) are covered in [C exercise 02](../../c/02-make/theory.md). This page builds on them.

## C++ conventions

make's built-in rules already know C++:

| Variable | Meaning | Default |
|----------|---------|---------|
| `CXX` | the C++ compiler | `g++` |
| `CXXFLAGS` | C++ compiler flags | empty |
| `CPPFLAGS` | preprocessor flags (`-I`, `-D`), shared by C and C++ | empty |
| `LDFLAGS` / `LDLIBS` | linker flags / libraries | empty |
| `AR` | the archiver | `ar` |

Append with `+=`, so users can add flags from the command line or the environment: `make CXXFLAGS=-Werror CXX=clang++`.

## A source tree, a mirrored build tree

Real projects have subdirectories. Compute the object list from the sources with substitution references:

```make
LIB_SRCS := $(wildcard src/geometry/*.cpp)
LIB_OBJS := $(LIB_SRCS:src/%.cpp=$(OUT)/%.o)   # src/geometry/circle.cpp -> build/release/geometry/circle.o

$(OUT)/%.o: src/%.cpp
	@mkdir -p $(@D)                          # $(@D): the directory part of the target
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
```

The `%` matches `geometry/circle`, slashes included, so one rule serves every directory. Keeping objects out of the source tree means `make clean` is just `rm -rf build`, and several modes (`build/release`, `build/debug`, `build/asan`) coexist.

`make print-LIB_OBJS` (a `print-%` rule that echoes `$($*)`) shows what a variable really contains.

## Static libraries

A static library is an archive of object files:

```make
$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^          # r: insert/replace, c: create, s: write the symbol index
```

At link time, the linker copies in only the members that resolve undefined symbols. Since it scans left to right, **a library must come after the objects that use it**:

```make
$(OUT)/shapes: $(APP_OBJS) $(LIB)
	$(CXX) $(LDFLAGS) $(APP_OBJS) -L$(OUT) -lgeometry $(LDLIBS) -o $@
```

`g++ -lgeometry main.o` fails with `undefined reference to geometry::parse_shape(...)`, because the library was scanned when nothing needed it yet. Listing the library as a prerequisite also relinks the program when the library changes.

## Header dependencies

`-MMD -MP` makes the compiler write a `.d` file next to each object, listing the headers it included:

```make
CPPFLAGS += -MMD -MP
-include $(wildcard $(OUT)/*/*.d)
```

In the solution, touching `include/geometry/shape.hpp` rebuilds exactly the five objects that include it, then the archive and both programs. Touching `circle.cpp` rebuilds only `circle.o`, the archive and the programs. `-MP` adds an empty rule for each header, so deleting a header does not break the build with "No rule to make target".

This matters more in C++ than in C: templates and inline functions live in headers, so most changes happen there.

## Parallel builds

`make -j8` runs up to eight recipes at once. It is only correct if **every** dependency is declared. Undeclared ones work by luck in a serial build, and fail randomly in a parallel one.

The classic trap is a generated header. `.d` files do not exist on the first build, so make does not know `main.o` needs `version.hpp`. With `-j`, it may compile `main.cpp` before the header is written. Declare it explicitly:

```make
$(OUT)/app/main.o: $(VERSION_HPP)
```

Use `make -j$(nproc) --output-sync` to keep each recipe's output together.

## Generated files that do not trigger rebuilds

A header containing the `git describe` version must be refreshed on every build, but should only **change** when the version does. Otherwise every build recompiles everything that includes it.

```make
$(VERSION_HPP): FORCE
	@mkdir -p $(@D)
	@echo '#define SHAPES_VERSION "$(VERSION)"' > $@.tmp
	@if cmp -s $@.tmp $@; then rm $@.tmp; else mv $@.tmp $@; fi
FORCE:
```

`FORCE` (an empty target with no recipe, always considered out of date) makes the rule run every time. `cmp` keeps the old file, and its old timestamp, when the content is identical. A second `make` then does nothing.

## Debugging a Makefile

```sh
make -n                 # print the commands without running them (dry run)
make --trace            # print why each target is rebuilt
make -p | less          # the whole database: variables, implicit rules
make print-CXXFLAGS     # with a print-% rule
$(info OBJS=$(OBJS))    # inside the Makefile, printed while parsing
make -d | less          # everything make considers (very verbose)
```

Common surprises:
- A recipe line must start with a **tab**.
- Each recipe line runs in its own shell, so `cd dir` does not carry to the next line. Use `cd dir && cmd`.
- `=` expands lazily (every time it is used), `:=` immediately. Use `:=` for `$(shell ...)` and `$(wildcard ...)`.
- A target name that is also a file or directory (`test`, `build`) needs `.PHONY`.

## Speeding up C++ builds

- `make -j$(nproc)`.
- **ccache**: `make CXX="ccache g++"` caches compilations, so a `make clean` followed by a rebuild is nearly free.
- Include less: forward declarations instead of `#include` in headers, and pimpl for heavy classes.
- Exercise 03's CMake generates Ninja files, which start faster than make on large trees.

## Debugging tips

The `debug` mode produces `-O0 -g3` binaries in `build/debug/`, so they never mix with release objects:

```sh
make debug
gdb --args build/debug/shapes      # then: break geometry::Polygon::area, run < tests/sample.txt
lldb -- build/debug/shapes         # then: b geometry::Polygon::area, process launch -i tests/sample.txt
```

## Common pitfalls

- Mixing modes in one object directory (a debug object linked into a release binary).
- `-lfoo` before the objects that need it.
- Forgetting that flags are not tracked: after changing `CXXFLAGS` by hand, `make clean`. The modes avoid this by using separate directories.
- `$(wildcard)` only sees files that exist when make **parses** the Makefile, not generated ones.
- Recursive make (`$(MAKE) -C subdir`) across directories hides dependencies from the parent make. A single Makefile that sees the whole tree is both faster and correct.

## Further reading

- GNU make manual: <https://www.gnu.org/software/make/manual/>, especially *Automatic Variables* and *Pattern Rules*
- Peter Miller, *Recursive Make Considered Harmful*
- `man ar`, `info make`
