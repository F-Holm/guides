# Programming Guides

Hands-on, exercise-based guides for programming languages, tools and their ecosystems.

The guides cover more than the language syntax. They also cover everything you need to ship real software with it: toolchains, build systems, dependency management, testing, debugging, networking (sockets and servers), cryptography, and the frameworks the ecosystem relies on (for example, Spring Boot for Java).

## Guides

| Guide | Status | Highlights |
|-------|--------|------------|
| [C](c/README.md) | Complete | gcc & clang, make & CMake, gdb & lldb, POSIX sockets, OpenSSL |
| [C++](cpp/README.md) | Complete | make & CMake, vcpkg/Conan, GoogleTest, Asio, OpenSSL |
| [Rust](rust/README.md) | Complete | cargo, gdb & lldb, tokio, axum, RustCrypto, rustls, FFI |
| [Java](java/README.md) | Planned | Maven & Gradle, JUnit, Spring Boot, JCA, TLS |
| [Python](python/README.md) | In progress | venv & uv, pytest, asyncio, FastAPI, cryptography |
| [SQL](sql/README.md) | Planned | PostgreSQL, query plans, transactions, pgcrypto |
| [MongoDB](mongodb/README.md) | Planned | mongosh, aggregation, schema design, drivers |
| [Bash](bash/README.md) | Complete | scripting, text processing, shellcheck, bats |
| [PowerShell](powershell/README.md) | Planned | object pipeline, modules, Pester, .NET crypto |
| [Docker](docker/README.md) | Planned | Dockerfiles, multi-stage builds, Compose, security |
| [Git](git/README.md) | Complete | internals, branching, history rewriting, signing |
| [GitHub CLI](github/README.md) | Planned | `gh` for repos, issues, PRs, Actions, API |

## Layout

Every guide (a *unit*) follows the same structure:

```
<unit>/
├── README.md              # dependencies, how to install them, and an index of exercises
├── .gitignore             # build artifacts for this unit's toolchain
├── .devcontainer/         # a container with every dependency of this unit preinstalled
├── <unit>.code-workspace  # the VS Code workspace: settings, extensions, tasks, debugging
└── NN-topic/
    ├── theory.md      # concepts explained with small, runnable examples
    ├── exercise.md    # the assignment: dependencies, requirements, how to test
    └── solution/      # a reference solution that builds and runs
```

- Exercises are numbered and meant to be done in order, but each `exercise.md` lists its own dependencies so you can jump straight to any topic.
- C and C++ solutions ship **both** a `Makefile` and a `CMakeLists.txt`, so you learn both build systems.
- Every unit that has a debugger includes a debugging exercise (for example, gdb **and** lldb for C).

## Dev containers

Each unit has its own [dev container](https://containers.dev/), so you do not need to install twelve toolchains on your machine, and every unit gets the exact tool versions its exercises were written for. You need:

- Docker: Docker Desktop on Windows and macOS, or Docker Engine on Linux (on Windows, enable Docker Desktop's WSL2 integration);
- [VS Code](https://code.visualstudio.com/) with the [Dev Containers](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers) extension.

To work on a unit:

1. Open `<unit>/<unit>.code-workspace` in VS Code (**File → Open Workspace from File**), for example `c/c.code-workspace`.
2. Run **Dev Containers: Reopen in Container**. VS Code builds the image the first time, then installs the unit's extensions.

How it works:

- The container mounts the **whole repository** at `/workspaces/guides` (so git works inside it), and opens the unit's folder.
- Units that need a database (SQL, MongoDB, Java) also start it as a second container with Docker Compose. Its data lives in a Docker volume and survives rebuilds.
- Without VS Code, the [Dev Container CLI](https://github.com/devcontainers/cli) works too: `devcontainer up --workspace-folder c`, then `devcontainer exec --workspace-folder c bash`.
- Each unit's README also explains how to install everything locally, if you prefer that.

## How to use these guides

1. Open the unit's dev container, or install the dependencies listed in the unit's `README.md`.
2. For each exercise, read `theory.md` and type out the examples yourself.
3. Solve `exercise.md` in your own folder **before** looking at `solution/`.
4. Compare your solution with the reference one; then try the stretch goals.

## Conventions

- All content is in English.
- Commits follow [Conventional Commits](https://www.conventionalcommits.org/) (`docs(c): ...`, `chore(c): ...`) and are atomic: one exercise or one logical change per commit.
- Install commands are given for Debian/Ubuntu, Fedora and macOS (Homebrew). On Windows, use WSL2 and follow the Debian/Ubuntu instructions unless a unit says otherwise (for example, PowerShell).
