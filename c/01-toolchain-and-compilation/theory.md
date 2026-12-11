# 01 · Toolchain and compilation

## Goals

- Understand what happens between `hello.c` and an executable.
- Drive each compilation stage by hand with `gcc` and `clang`.
- Know the compiler flags you will use in every other exercise.

## The four stages

A *toolchain* is the set of programs that turn source code into an executable. When you run `gcc hello.c`, the driver (`gcc` or `clang`) calls several tools in sequence:

```
hello.c ──preprocessor──▶ hello.i ──compiler──▶ hello.s ──assembler──▶ hello.o ──linker──▶ hello
         (cpp)                      (cc1)                  (as)                    (ld)
```

| Stage | Flag that stops after it | Output | What it does |
|-------|--------------------------|--------|--------------|
| Preprocess | `-E` | `.i` | expands `#include`, `#define`, `#if`; removes comments |
| Compile | `-S` | `.s` | translates C into assembly for the target CPU |
| Assemble | `-c` | `.o` | turns assembly into machine code (an *object file*) |
| Link | (none) | executable | combines object files and libraries, resolves symbols |

```c
/* hello.c */
#include <stdio.h>

#define GREETING "Hello"

int main(void) {
    printf("%s, world!\n", GREETING);
    return 0;
}
```

```sh
gcc -E hello.c -o hello.i      # look at it: stdio.h is pasted in, GREETING is gone
gcc -S hello.i -o hello.s      # human-readable assembly
gcc -c hello.s -o hello.o      # machine code, not runnable yet
gcc hello.o -o hello           # link with the C library (libc)
./hello
```

`-save-temps` keeps every intermediate file in a single command: `gcc -save-temps hello.c`.

## GCC and LLVM

There are two major open-source toolchains:

| | GCC | LLVM |
|-|-----|------|
| C compiler driver | `gcc` | `clang` |
| Debugger | `gdb` | `lldb` |
| Linker | `ld` (GNU bfd) / `ld.gold` | `lld` |
| Static analysis | `-fanalyzer` | `clang-tidy`, `scan-build` |

`clang` accepts almost all of `gcc`'s flags, so in this guide you can swap one for the other. Building with both is a cheap way to catch more warnings. `cc` is usually a symlink to the system's default compiler.

```sh
clang -Wall hello.c -o hello
cc --version            # which compiler is "cc" on this machine?
```

## Inspecting object files

```sh
nm hello.o              # symbols: T = defined in text, U = undefined (needed from elsewhere)
objdump -d hello.o      # disassemble
file hello              # ELF 64-bit LSB executable, ...
ldd hello               # shared libraries it needs at run time (Linux)
```

Here `nm hello.o` shows `T main` and `U printf`. `printf` is undefined until the linker finds it in libc.

## Flags you will use everywhere

| Flag | Meaning |
|------|---------|
| `-std=c17` | language standard (use `-std=gnu17` to allow GNU extensions) |
| `-Wall -Wextra` | enable most useful warnings |
| `-Wpedantic` | warn about anything that is not strict ISO C |
| `-Werror` | turn warnings into errors (good in CI) |
| `-O0` / `-O2` / `-O3` / `-Os` | optimization level (none, normal, aggressive, size) |
| `-g` / `-g3` | debug info (`-g3` also includes macros) |
| `-o file` | output file name |
| `-I dir` | add a header search directory |
| `-D NAME=value` | define a macro, like `#define` |
| `-L dir` / `-l name` | library search directory / link `libname` |
| `-c` | compile only, do not link |

Warnings matter. This compiles, but it is wrong:

```c
#include <stdio.h>
int main(void) {
    int x;
    printf("%d\n", x);      /* x is uninitialized */
    printf("%s\n", 42);     /* wrong format specifier */
}
```

```sh
gcc -Wall -Wextra bad.c
# warning: 'x' is used uninitialized [-Wuninitialized]
# warning: format '%s' expects argument of type 'char *', but argument 2 has type 'int' [-Wformat=]
```

## Compiling multiple files

Each `.c` file is a separate *translation unit*, compiled independently into its own `.o`. The linker joins them.

```sh
gcc -c main.c -o main.o
gcc -c greet.c -o greet.o
gcc main.o greet.o -o app
```

If you change only `greet.c`, you only need to recompile `greet.o` and re-link. Build systems (exercises 02 and 03) automate exactly this.

## Common pitfalls

- **Forgetting `-Wall -Wextra`.** The default warning set is very small.
- **"undefined reference to `foo`".** That is a *linker* error: the function was declared but no object file or library defines it. Check that you passed every `.c`/`.o` and `-l` flag.
- **"implicit declaration of function".** You called a function without including its header. In C99 and later this is an error-in-waiting; treat it as one.
- **Library order.** With GNU ld, put `-lfoo` *after* the objects that use it: `gcc main.o -lm`, not `gcc -lm main.o`.

## Further reading

- `man gcc`, `man clang`, `man nm`, `man objdump`
- GCC warning options: <https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html>
- Clang command-line reference: <https://clang.llvm.org/docs/ClangCommandLineReference.html>
