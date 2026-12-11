# 12 · Exercise: `libtextkit`, plus plugins

## Dependencies

- `make` or `cmake`, and `gcc` or `clang`
- `binutils` (`nm`, `readelf`) and `ldd`, which are part of glibc's tools on Linux

```sh
sudo apt install build-essential clang cmake binutils    # Debian/Ubuntu
sudo dnf install gcc clang make cmake binutils           # Fedora
```

This exercise targets Linux (ELF). On macOS, the concepts carry over with the differences listed at the end of the theory.

## Goal

Build a small text library both as a static and as a properly versioned shared library, link one program against each, and extend the program with plugins loaded through `dlopen`.

## Requirements

1. **The library** (`include/textkit.h`, `lib/textkit.c`):
   - `size_t tk_word_count(const char *s)`, `void tk_reverse(char *s)` (in place), `void tk_capitalize(char *s)` (uppercase the first letter of each word), and `const char *tk_version(void)`, which returns `"1.0.0"`.
   - Only these four symbols are exported: compile with `-fvisibility=hidden` and mark the API with a `TK_API` macro. A non-`static` internal helper (for example `tk_is_word_char`) must **not** appear in `nm -D`.
2. **Build outputs** (with make in `build/`, and the same with CMake):
   - `lib/libtextkit.a`
   - `lib/libtextkit.so.1.0.0` with soname `libtextkit.so.1`, plus the symlinks `libtextkit.so.1` and `libtextkit.so`
   - `bin/textapp-static`, linked against the `.a` (`ldd` shows no libtextkit)
   - `bin/textapp`, linked against the `.so`, with `RUNPATH` `$ORIGIN/../lib`, so it runs from any working directory without `LD_LIBRARY_PATH`
   - `plugins/upper.so` and `plugins/rot13.so`
3. **The plugin API** (`include/plugin.h`):

   ```c
   #define TEXTKIT_PLUGIN_API 1
   struct textkit_plugin {
       int api_version;
       const char *name;
       void (*transform)(char *text);
   };
   ```

   Each plugin exports exactly one symbol: `const struct textkit_plugin textkit_plugin`.
4. **The app**: `textapp "<text>" [plugin.so ...]` prints the library version, the word count, the capitalized and reversed text, and then the result of applying every plugin in order. Each plugin is loaded with `dlopen(RTLD_NOW | RTLD_LOCAL)`, its `api_version` is checked, and it is `dlclose`d at the end. A plugin that fails to load prints `dlerror()` and is skipped.
5. `make install PREFIX=/tmp/tk` and `cmake --install build-cmake --prefix /tmp/tk` produce the `bin/`, `lib/` and `include/` layout, and the installed `textapp` still runs.

## Example

```
$ ./build/bin/textapp "hello shared world" build/plugins/upper.so build/plugins/rot13.so
textkit 1.0.0
words:       3
capitalized: Hello Shared World
reversed:    dlrow derahs olleh
[upper] HELLO SHARED WORLD
[rot13] URYYB FUNERQ JBEYQ
```

## How to test

```sh
make
ldd build/bin/textapp | grep textkit             # => .../build/bin/../lib/libtextkit.so.1
ldd build/bin/textapp-static | grep textkit      # nothing
readelf -d build/bin/textapp | grep -E 'NEEDED|RUNPATH'
readelf -d build/lib/libtextkit.so.1.0.0 | grep SONAME
nm -D --defined-only build/lib/libtextkit.so     # exactly the four tk_* functions
cd / && ~/path/to/solution/build/bin/textapp "works from anywhere"
./build/bin/textapp hi /nonexistent.so           # error message, continues
```

## Stretch goals

- Release `1.1.0` with a new function. Old binaries keep working without being relinked. Then change a function's signature, which is a breaking change, and bump the soname to `libtextkit.so.2`.
- Use GNU symbol versioning (`-Wl,--version-script`) to hide everything not listed in a map file.
- Write a plugin that itself calls into `libtextkit`. Which rpath does it need?
