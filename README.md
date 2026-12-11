# Programming Guides

Hands-on, exercise-based guides for programming languages, tools and their ecosystems.

The guides cover more than the language syntax. They also cover everything you need to ship real software with it: toolchains, build systems, dependency management, testing, debugging, networking (sockets and servers), cryptography, and the frameworks the ecosystem relies on (for example, Spring Boot for Java).

## Guides

| Guide | Status | Highlights |
|-------|--------|------------|
| [C](c/README.md) | Complete | gcc & clang, make & CMake, gdb & lldb, POSIX sockets, OpenSSL |
| [C++](cpp/README.md) | Planned | make & CMake, vcpkg/Conan, GoogleTest, Asio, OpenSSL |
| [Rust](rust/README.md) | Planned | cargo, tokio, axum, RustCrypto, rustls |
| [Java](java/README.md) | Planned | Maven & Gradle, JUnit, Spring Boot, JCA, TLS |
| [Python](python/README.md) | Planned | venv & uv, pytest, asyncio, FastAPI, cryptography |
| [SQL](sql/README.md) | Planned | PostgreSQL, query plans, transactions, pgcrypto |
| [MongoDB](mongodb/README.md) | Planned | mongosh, aggregation, schema design, drivers |
| [Bash](bash/README.md) | Planned | scripting, text processing, shellcheck, bats |
| [PowerShell](powershell/README.md) | Planned | object pipeline, modules, Pester, .NET crypto |
| [Docker](docker/README.md) | Planned | Dockerfiles, multi-stage builds, Compose, security |
| [Git](git/README.md) | Planned | internals, branching, history rewriting, signing |
| [GitHub CLI](github/README.md) | Planned | `gh` for repos, issues, PRs, Actions, API |

## Layout

Every guide (a *unit*) follows the same structure:

```
<unit>/
├── README.md          # dependencies, how to install them, and an index of exercises
├── .gitignore         # build artifacts for this unit's toolchain
└── NN-topic/
    ├── theory.md      # concepts explained with small, runnable examples
    ├── exercise.md    # the assignment: dependencies, requirements, how to test
    └── solution/      # a reference solution that builds and runs
```

- Exercises are numbered and meant to be done in order, but each `exercise.md` lists its own dependencies so you can jump straight to any topic.
- C and C++ solutions ship **both** a `Makefile` and a `CMakeLists.txt`, so you learn both build systems.
- Every unit that has a debugger includes a debugging exercise (for example, gdb **and** lldb for C).

## How to use these guides

1. Install the dependencies listed in the unit's `README.md`.
2. For each exercise, read `theory.md` and type out the examples yourself.
3. Solve `exercise.md` in your own folder **before** looking at `solution/`.
4. Compare your solution with the reference one; then try the stretch goals.

## Conventions

- All content is in English.
- Commits follow [Conventional Commits](https://www.conventionalcommits.org/) (`docs(c): ...`, `chore(c): ...`) and are atomic: one exercise or one logical change per commit.
- Install commands are given for Debian/Ubuntu, Fedora and macOS (Homebrew). On Windows, use WSL2 and follow the Debian/Ubuntu instructions unless a unit says otherwise (for example, PowerShell).
