# 01 · Exercise: build a program stage by stage

## Dependencies

- `gcc` and `clang`, plus `binutils` (`nm`, `objdump`)

```sh
sudo apt install build-essential clang          # Debian/Ubuntu
sudo dnf install gcc clang binutils             # Fedora
xcode-select --install                          # macOS
```

## Goal

Write a small multi-file program, build it one stage at a time, and inspect what each stage produces.

## Requirements

1. Create these files:
   - `include/greet.h`: declares `void greet(const char *name);` and `int greet_count(void);`.
   - `src/greet.c`: implements both. `greet` prints `Hello, <name>!` and increments a counter that `greet_count` returns.
   - `src/main.c`: calls `greet` once for each command-line argument (or with `"world"` when there are none), then prints `Greeted N time(s).`.
2. Write a script `stages.sh` that builds the program **by hand**, stage by stage, into a `build/` directory:
   - `build/main.i` and `build/greet.i` (preprocessed)
   - `build/main.s` and `build/greet.s` (assembly)
   - `build/main.o` and `build/greet.o` (objects)
   - `build/greet` (the linked executable)
3. The script accepts the compiler through the `CC` environment variable (default `cc`), so both `CC=gcc ./stages.sh` and `CC=clang ./stages.sh` work.
4. Compile with `-std=c17 -Wall -Wextra -Wpedantic`, and make sure the build has **zero** warnings with both compilers.
5. Answer these in a `NOTES.md`:
   - How many lines does `build/main.i` have, and why so many?
   - Which symbols does `nm build/main.o` list as `U` (undefined)? Which file defines each one?
   - What error do you get if you link only `build/main.o`? Which stage produces it?

## Build & run

```sh
./stages.sh
./build/greet Ana Bob       # Hello, Ana!  Hello, Bob!  Greeted 2 time(s).

# The reference solution also ships a Makefile and a CMakeLists.txt (explained in 02 and 03):
make && ./build/release/greet
cmake -S . -B build-cmake && cmake --build build-cmake && ./build-cmake/greet
```

## Expected output

```
$ ./build/greet
Hello, world!
Greeted 1 time(s).
$ ./build/greet Ana Bob
Hello, Ana!
Hello, Bob!
Greeted 2 time(s).
```

## Stretch goals

- Compare `build/greet.s` with `-O0` and `-O2`. What disappeared?
- Run `objdump -d build/greet.o` and find the call to `printf` (or `puts`: why might the compiler pick `puts`?).
- Link with `clang -fuse-ld=lld` if `lld` is installed.
