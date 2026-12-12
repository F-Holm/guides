# Python

> **Status: in progress.** Exercises with a link are complete; the others are coming.

A guide to Python 3.12+: the language, virtual environments and packaging (venv, pip, uv, `pyproject.toml`), typing, testing with pytest, debugging, concurrency and asyncio, networking, web APIs with FastAPI, and cryptography and TLS.

## Dependencies

| Tool | Used for |
|------|----------|
| Python ≥ 3.12, `venv`, `pip` | the interpreter and environments |
| `uv` | fast project and dependency management |
| `pytest`, `ruff`, `mypy` | testing, linting/formatting, type checking |
| `pdb`, `debugpy` | debugging (built in; remote debugging) |
| `cryptography`, FastAPI, `httpx` | libraries for the crypto and web exercises (installed per project) |
| `openssl` CLI, `curl`, `netcat` | testing crypto output and servers |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `python/python.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is the official Python 3.12 dev container (Debian), plus uv, ruff and mypy. Each exercise still gets its own virtual environment (`uv sync` or `python -m venv .venv`): select it with **Python: Select Interpreter**.
- The workspace enables pytest in the Testing view, and has debugpy launch configurations for the current file, for attaching to a process, and for remote debugging on port 5678.

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install python3 python3-venv python3-pip python3-dev openssl curl netcat-openbsd
curl -LsSf https://astral.sh/uv/install.sh | sh
```

**Fedora**

```sh
sudo dnf install python3 python3-pip python3-devel openssl curl nmap-ncat
curl -LsSf https://astral.sh/uv/install.sh | sh
```

**macOS** (Homebrew)

```sh
brew install python@3.12 uv openssl@3
```

**Tools** (all platforms; isolated from your projects)

```sh
uv tool install ruff && uv tool install mypy
uv python install 3.12           # optional: a uv-managed interpreter
```

### Check your setup

```sh
python3 --version && uv --version && ruff --version && mypy --version
```

### The solutions

From exercise 02 on, each `solution/` is a small project, with a `pyproject.toml` and its tests. `uv run` creates the virtual environment, with the exact versions of `uv.lock`:

```sh
cd 03-syntax-and-data-types/solution
uv run pytest
```

To check **your** work, start a project with the same file names, copy the `tests/` folder of the solution into it, and run `uv run pytest` there:

```sh
uv init --bare --python 3.12 ~/scratch/words && cd ~/scratch/words
uv add --dev pytest
cp -r /path/to/guides/python/03-syntax-and-data-types/solution/tests .
uv run python -m pytest
```

`python -m pytest` adds the current folder to the places where Python looks for modules. All the code passes `ruff check` and `ruff format --check`, with the style of [`ruff.toml`](ruff.toml), and, from exercise 08 on, `mypy --strict`.

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | [The interpreter and virtual environments](01-interpreter-and-virtual-environments/theory.md) | the REPL, `python -m`, `sys.path`, `venv`, `pip`, tracebacks |
| 02 | [Packaging](02-packaging/theory.md) | `pyproject.toml`, `uv`, lock files, the `src` layout, entry points, data files, wheels |
| 03 | [Syntax and data types](03-syntax-and-data-types/theory.md) | numbers and `Decimal`, strings, lists, tuples, dicts, sets, comprehensions, `match` |
| 04 | [Functions and closures](04-functions-and-closures/theory.md) | kinds of parameters, closures, `nonlocal`, decorators, `functools`, `inspect.signature` |
| 05 | [Classes and dataclasses](05-classes-and-dataclasses/theory.md) | classes, properties, inheritance, special methods, `dataclasses`, `enum`, values and entities |
| 06 | [Exceptions and context managers](06-exceptions-and-context-managers/theory.md) | `try`, your own errors and their causes, exception groups, `with`, `contextlib` |
| 07 | [Iterators and generators](07-iterators-and-generators/theory.md) | the iterator protocol, `yield`, pipelines, `itertools`, `send` |
| 08 | Type hints | annotations, generics, `Protocol`, mypy |
| 09 | Modules and packages | imports, `__init__.py`, namespace packages |
| 10 | Files and paths | `pathlib`, text vs binary, `json`, `csv` |
| 11 | Testing with pytest | fixtures, parametrize, mocking, coverage |
| 12 | Debugging | `pdb`/`breakpoint()`, post-mortem, debugpy, `faulthandler`, tracebacks |
| 13 | Concurrency | the GIL, `threading`, `multiprocessing`, `concurrent.futures` |
| 14 | asyncio | coroutines, tasks, `TaskGroup`, timeouts |
| 15 | Sockets | `socket`, a TCP client and server, framing |
| 16 | asyncio server | `asyncio.start_server`, a multi-client chat |
| 17 | HTTP with FastAPI | routes, Pydantic models, dependency injection, testing |
| 18 | Hashing and secrets | `hashlib`, `hmac`, `secrets`, password hashing |
| 19 | The `cryptography` library | AES-GCM, Ed25519, X25519, key serialization |
| 20 | TLS with `ssl` | `SSLContext`, certificate verification, a TLS server |
| 21 | Capstone | an asyncio TLS chat server |
