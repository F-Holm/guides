# C

A complete guide to C (C17) on POSIX systems: the language, two toolchains (GCC and LLVM), two build systems (make and CMake), dependency management, debugging, systems programming, networking and cryptography with OpenSSL.

## Dependencies

| Tool | Used for | Exercises |
|------|----------|-----------|
| `gcc` | GCC compiler | all |
| `clang` | LLVM compiler (and MemorySanitizer) | all, 24, 25 |
| `make` | build system | all |
| `cmake` ≥ 3.20 | build system generator | all |
| `gdb` | GNU debugger | 24 (and "Debugging tips" sections) |
| `lldb` | LLVM debugger | 24 (and "Debugging tips" sections) |
| `valgrind` | memory error detector | 08, 25 |
| `clang-tidy` | static analyzer / linter | 25 |
| `pkg-config` | locating installed libraries | 13, 21–23, 27 |
| OpenSSL 3 dev headers | hashing, encryption, signatures, TLS | 13, 21–23, 27 |
| `netcat`, `curl` | testing servers | 17–20, 23, 27 |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `c/c.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is Ubuntu 26.04, the release the solutions were verified on (GCC 15, Clang/LLDB 21, CMake 4, OpenSSL 3.5), with the man pages restored (`man 3 SSL_read`).
- The container may use ptrace and disable ASLR, so gdb, lldb (including attaching to a process) and every sanitizer work. Core dumps are written where the Docker host's `core_pattern` says. If none appears in exercise 24, check `cat /proc/sys/kernel/core_pattern`.
- The workspace adds tasks (**make debug** and **make test** for the exercise of the open file) and launch configurations for gdb and lldb (CodeLLDB).

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install build-essential clang lldb gdb cmake valgrind clang-tidy \
                 pkg-config libssl-dev netcat-openbsd curl
```

**Fedora**

```sh
sudo dnf install gcc make clang lldb gdb cmake valgrind clang-tools-extra \
                 pkgconf-pkg-config openssl-devel nmap-ncat curl
```

**macOS** (Homebrew)

```sh
xcode-select --install          # clang, lldb, make
brew install gcc cmake pkg-config openssl@3 llvm
# gdb and valgrind do not run on Apple Silicon: use lldb and the sanitizers instead.
# OpenSSL is keg-only; point pkg-config at it:
export PKG_CONFIG_PATH="$(brew --prefix openssl@3)/lib/pkgconfig"
```

### Check your setup

```sh
gcc --version && clang --version && make --version && cmake --version
gdb --version && lldb --version
pkg-config --modversion openssl     # should print 3.x
```

## How solutions are built

Every `solution/` folder can be built in two ways:

```sh
# make: the output goes to build/<mode>/
make                 # release build (-O2)
make debug           # -O0 -g3, for gdb/lldb
make asan            # AddressSanitizer + UndefinedBehaviorSanitizer
make CC=clang        # use the LLVM toolchain instead of GCC
make run             # build and run (where it makes sense)
make clean

# CMake: out-of-source build in build-cmake/ (kept apart from make's build/)
cmake -S . -B build-cmake -DCMAKE_BUILD_TYPE=Debug   # or Release (the default)
cmake --build build-cmake
CC=clang cmake -S . -B build-clang                   # LLVM toolchain
cmake -S . -B build-asan -DSANITIZE=ON               # sanitizers
```

## Exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | [Toolchain and compilation](01-toolchain-and-compilation/theory.md) | preprocess/compile/assemble/link, compiler flags, warnings |
| 02 | [Make](02-make/theory.md) | rules, variables, pattern rules, phony targets, auto-dependencies |
| 03 | [CMake](03-cmake/theory.md) | targets, out-of-source builds, build types, `target_*` commands |
| 04 | [Types, operators and control flow](04-types-operators-control-flow/theory.md) | integer types, `stdint.h`, conversions, undefined behavior |
| 05 | [Functions and multi-file programs](05-functions-and-multi-file-programs/theory.md) | headers, include guards, `static`/`extern`, linkage |
| 06 | [Pointers and arrays](06-pointers-and-arrays/theory.md) | pointer arithmetic, array decay, `const`, function pointers |
| 07 | [Strings](07-strings/theory.md) | null-terminated strings, safe copying, `snprintf`, parsing |
| 08 | [Dynamic memory](08-dynamic-memory/theory.md) | `malloc`/`realloc`/`free`, ownership, valgrind, ASan |
| 09 | [Structs, unions and enums](09-structs-unions-enums/theory.md) | layout, padding, tagged unions, opaque types |
| 10 | [File I/O](10-file-io/theory.md) | `stdio`, binary files, POSIX `open`/`read`/`write` |
| 11 | [The preprocessor](11-preprocessor/theory.md) | macros, conditional compilation, X-macros |
| 12 | [Static and shared libraries](12-static-and-shared-libraries/theory.md) | `ar`, `-fPIC`, `.so`, rpath, libraries in make and CMake |
| 13 | [Dependency management](13-dependency-management/theory.md) | pkg-config, `find_package`, `FetchContent`, vendoring |
| 14 | [Error handling](14-error-handling/theory.md) | `errno`, `perror`, return-code conventions, `goto` cleanup |
| 15 | [Processes and signals](15-processes-and-signals/theory.md) | `fork`/`exec`/`wait`, pipes, `sigaction` |
| 16 | [Threads](16-threads/theory.md) | pthreads, mutexes, condition variables, producer/consumer |
| 17 | [TCP sockets](17-tcp-sockets/theory.md) | client/server, `getaddrinfo`, byte order, framing |
| 18 | [UDP sockets](18-udp-sockets/theory.md) | datagrams, timeouts, a request/response protocol |
| 19 | [Concurrent server](19-concurrent-server/theory.md) | `poll`, non-blocking I/O, multi-client chat |
| 20 | [HTTP server](20-http-server/theory.md) | HTTP/1.1, parsing requests, serving static files |
| 21 | [Hashing and symmetric crypto](21-hashing-and-symmetric-crypto/theory.md) | OpenSSL EVP, SHA-256, HMAC, AES-256-GCM |
| 22 | [Public-key crypto](22-public-key-crypto/theory.md) | Ed25519 signatures, X25519 key exchange, PEM keys |
| 23 | [TLS](23-tls/theory.md) | `SSL_CTX`, certificates, TLS client and server |
| 24 | [Debugging with gdb and lldb](24-debugging-with-gdb-and-lldb/theory.md) | breakpoints, watchpoints, core dumps, threads, GCC vs LLVM |
| 25 | [Sanitizers and static analysis](25-sanitizers-and-static-analysis/theory.md) | ASan, UBSan, TSan, MSan, valgrind, `-fanalyzer`, clang-tidy |
| 26 | [Testing](26-testing/theory.md) | `assert`, a minimal test framework, CTest |
| 27 | [Capstone: encrypted chat](27-capstone-encrypted-chat/theory.md) | `poll` + TLS: a multi-client chat server over TLS |
