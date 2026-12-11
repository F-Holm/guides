# 02 · Exercise: a Makefile from scratch

## Dependencies

- `make`, `gcc` or `clang`

```sh
sudo apt install build-essential clang     # Debian/Ubuntu
sudo dnf install make gcc clang            # Fedora
xcode-select --install                     # macOS
```

## Goal

Write a production-quality Makefile for a small command-line tool, `stats`, which reads numbers from standard input and prints summary statistics.

## The program

Write the C code first (it is short):

- `include/stats.h` / `src/stats.c`: `double stats_mean(const double *v, size_t n)`, `stats_stddev` (population standard deviation, needs `sqrt` from `<math.h>`), `stats_min` and `stats_max`.
- `include/input.h` / `src/input.c`: `size_t read_numbers(FILE *in, double *out, size_t max)` reads whitespace-separated numbers until EOF or `max`, and skips tokens that are not numbers.
- `src/main.c`: reads up to 1024 numbers from `stdin` and prints:

```
count:  5
min:    1.00
max:    5.00
mean:   3.00
stddev: 1.41
```

If no numbers are read, print `no input` to `stderr` and exit with status 1.

## Makefile requirements

1. `make` builds `build/release/stats`. Object files go to `build/<mode>/`, never next to the sources.
2. Sources are discovered with `$(wildcard ...)`. Adding a new `.c` file to `src/` needs no Makefile edits.
3. A single **pattern rule** compiles every object file.
4. Header dependencies are generated automatically (`-MMD -MP`): after `touch include/stats.h`, `make` rebuilds exactly `stats.o`, `main.o` and the executable, but not `input.o` (unless it includes `stats.h`).
5. Modes: `make debug` → `build/debug/` with `-O0 -g3`; `make asan` → `build/asan/` with `-fsanitize=address,undefined`.
6. `CC`, `CFLAGS`, `PREFIX` and `DESTDIR` can be overridden: `make CC=clang`, `CFLAGS=-Werror make`.
7. Targets: `all` (default), `debug`, `asan`, `run`, `test`, `install`, `uninstall`, `clean`, all declared `.PHONY`.
8. `make test` pipes `tests/input.txt` into the program and compares the output with `tests/expected.txt` using `diff`. It must fail (non-zero exit status) if they differ.
9. `make -j8` works (no missing dependencies) and running `make` twice in a row prints `Nothing to be done` (or does nothing).
10. `make install PREFIX=$HOME/.local` installs to `~/.local/bin/stats`, and `make install DESTDIR=/tmp/stage` installs to `/tmp/stage/usr/local/bin/stats`.

## How to test

```sh
make && echo "1 2 3 4 5" | ./build/release/stats
make test
touch include/input.h && make --trace     # what gets rebuilt?
make -n install DESTDIR=/tmp/stage        # dry run
make CC=clang MODE=debug                  # LLVM debug build
```

## Stretch goals

- Add a `help` target that prints the available targets.
- Add `make format` that runs `clang-format -i` on every source file (when it is installed).
- Generate a `build/version.h` from `git describe` and make the program print it with `--version`.
