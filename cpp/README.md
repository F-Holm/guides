# C++

> **Status: in progress.** Exercises with a link are complete; the others are coming.

A guide to modern C++ (C++23): the language, two toolchains (GCC and LLVM), two build systems (make and CMake), package managers (vcpkg and Conan), testing with GoogleTest, debugging, networking with Asio, and cryptography and TLS with OpenSSL.

## Dependencies

| Tool | Used for |
|------|----------|
| `g++`, `clang++` | GCC and LLVM compilers |
| `make`, `cmake` ≥ 3.24, `ninja` | build systems |
| `gdb`, `lldb` | debuggers (with STL pretty-printers) |
| `clang-tidy`, `clang-format`, `valgrind` | static analysis, formatting, memory checking |
| vcpkg, Conan 2 | package managers |
| GoogleTest | unit testing |
| Asio (standalone) | asynchronous networking; exercises 18 and later download a pinned release (1.39), because distribution packages may predate the 1.31 features they use |
| OpenSSL 3 dev headers, `pkg-config` | hashing, encryption, TLS |
| `netcat`, `curl` | testing servers |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `cpp/cpp.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image uses the same Ubuntu 26.04 base as the [C guide](../c/README.md), plus Ninja, GoogleTest, Asio and Conan 2 (with a detected profile). vcpkg is not preinstalled: when you reach exercise 04, clone it inside the container as shown below.
- The container may use ptrace and disable ASLR, so gdb, lldb (including attaching to a process) and every sanitizer work.
- The workspace adds tasks (**make debug** and **make test** for the exercise of the open file) and launch configurations for gdb (with STL pretty-printers) and lldb (CodeLLDB).

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install build-essential clang lldb gdb cmake ninja-build clang-tidy clang-format \
                 valgrind pkg-config libssl-dev libgtest-dev libasio-dev pipx \
                 netcat-openbsd curl zip unzip tar
```

**Fedora**

```sh
sudo dnf install gcc-c++ make clang lldb gdb cmake ninja-build clang-tools-extra valgrind \
                 pkgconf-pkg-config openssl-devel gtest-devel asio-devel pipx nmap-ncat curl
```

**macOS** (Homebrew)

```sh
xcode-select --install
brew install cmake ninja llvm pkg-config openssl@3 googletest asio pipx
export PKG_CONFIG_PATH="$(brew --prefix openssl@3)/lib/pkgconfig"
```

**Package managers** (all platforms)

```sh
pipx install conan && conan profile detect           # Conan 2
git clone https://github.com/microsoft/vcpkg ~/vcpkg && ~/vcpkg/bootstrap-vcpkg.sh
export VCPKG_ROOT=~/vcpkg                             # add to your shell profile
```

### Check your setup

```sh
g++ --version && clang++ --version && cmake --version && ninja --version
gdb --version && lldb --version && conan --version
pkg-config --modversion openssl     # should print 3.x
```

## How solutions are built

Every `solution/` folder can be built in two ways:

```sh
# make: the output goes to build/<mode>/
make                 # release build (-O2)
make debug           # -O0 -g3, for gdb/lldb
make asan            # AddressSanitizer + UndefinedBehaviorSanitizer
make CXX=clang++     # use the LLVM toolchain instead of GCC
make test            # build and run the tests
make clean

# CMake: out-of-source build in build-cmake/ (kept apart from make's build/)
cmake -S . -B build-cmake -G Ninja -DCMAKE_BUILD_TYPE=Debug   # or Release (the default)
cmake --build build-cmake
ctest --test-dir build-cmake
CXX=clang++ cmake -S . -B build-clang -G Ninja                # LLVM toolchain
cmake -S . -B build-asan -G Ninja -DSANITIZE=ON               # sanitizers
```

All solutions use C++23 (`-std=c++23`) and are tested with GCC 15 and Clang 21.

## Exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | [Toolchain and compilation](01-toolchain-and-compilation/theory.md) | `g++` vs `clang++`, standards (`-std=c++23`), warnings, name mangling, `extern "C"` |
| 02 | [Make](02-make/theory.md) | C++ conventions, source trees, static libraries, link order, generated headers, `make -j` |
| 03 | [CMake](03-cmake/theory.md) | usage requirements, INTERFACE and ALIAS targets, visibility, install/export, `find_package`, presets |
| 04 | [Package managers](04-package-managers/theory.md) | FetchContent, vcpkg manifests, Conan 2, vendoring, pinning and hashes |
| 05 | [Classes and RAII](05-classes-and-raii/theory.md) | invariants, constructors and destructors, RAII, rule of zero/five, move-only handles, copy-and-swap |
| 06 | [Move semantics](06-move-semantics/theory.md) | value categories, `std::move`, `noexcept` moves, copy elision, perfect forwarding, a vector from scratch |
| 07 | [Templates](07-templates/theory.md) | function and class templates, concepts, `requires`, variadic templates and folds, `if constexpr`, CTAD, `constexpr` |
| 08 | [STL containers and algorithms](08-stl-containers-and-algorithms/theory.md) | `vector`, `map`, `unordered_map`, `set`, heaps, iterators and invalidation, `<algorithm>`, ranges, projections |
| 09 | [Smart pointers](09-smart-pointers/theory.md) | `unique_ptr`, `shared_ptr`, `weak_ptr`, ownership trees, reference cycles, `enable_shared_from_this`, custom deleters |
| 10 | [Error handling](10-error-handling/theory.md) | exceptions, exception safety guarantees, `std::optional`, `std::expected` and monadic chaining, `std::error_code` |
| 11 | [Lambdas and ranges](11-lambdas-and-ranges/theory.md) | captures, `mutable`, generic and recursive lambdas (deducing this), `std::function`, views, projections, C++23 range adaptors |
| 12 | [Concurrency](12-concurrency/theory.md) | `std::jthread`, stop tokens, mutexes, condition variables, atomics, futures, a blocking queue and a thread pool, ThreadSanitizer |
| 13 | [Filesystem and I/O](13-filesystem-and-io/theory.md) | paths, directory walks, metadata, `error_code` vs exceptions, text and binary streams, `std::format` |
| 14 | [Testing with GoogleTest](14-testing-with-googletest/theory.md) | GoogleTest: assertions, fixtures, parameterized and death tests; gMock; FetchContent; `gtest_discover_tests`; coverage |
| 15 | [Debugging with gdb and lldb](15-debugging-with-gdb-and-lldb/theory.md) | gdb with g++ and lldb with clang++: exceptions, pretty-printers, templates and overloads, vtables and slicing, attaching, core dumps |
| 16 | [Sanitizers and static analysis](16-sanitizers-and-static-analysis/theory.md) | ASan, UBSan, TSan, libstdc++ assertions and debug mode, valgrind, warnings, clang analyzer, clang-tidy, cppcheck |
| 17 | [Sockets with RAII](17-sockets-with-raii/theory.md) | an owning descriptor type, `std::system_error`, partial writes and `SIGPIPE`, a thread-per-client server, clean shutdown with `sigwait` |
| 18 | [Asynchronous server with Asio](18-async-server-with-asio/theory.md) | `io_context`, coroutines, `cancel_after` timeouts, strands, `signal_set` shutdown, a load generator |
| 19 | [HTTP server](19-http-server/theory.md) | parsing HTTP/1.1 with `std::expected`, keep-alive and pipelining, safe path resolution, ETags, streaming, lingering close |
| 20 | [OpenSSL wrappers](20-openssl-wrappers/theory.md) | `unique_ptr` handles with `template <auto>` deleters, the error queue as exceptions, `span` and fixed-size key types, a wiping allocator, hashing, HMAC, PBKDF2, AES-GCM, Ed25519 |
| 21 | [TLS with Asio](21-tls-with-asio/theory.md) | `ssl::context` and `ssl::stream`, chain, date and host name verification, SNI, mutual TLS, a test PKI, testing against `s_client`/`s_server` |
| 22 | [Capstone](22-capstone-tls-chat/theory.md) | a multi-room chat over TLS 1.3 with client certificates as identity, an I/O-free hub behind one mutex, reader and writer coroutines per session, backpressure for slow readers, testing with FIFOs and `kill -STOP` |
