# Bash

> **Status: in progress.** Exercises with a link are complete; the others are coming.

A guide to Bash 5 scripting: the shell's syntax and expansions, writing robust scripts, text processing, processes and signals, networking and cryptography from the command line, linting with shellcheck, testing with bats, and debugging.

## Dependencies

| Tool | Used for |
|------|----------|
| `bash` ≥ 5 | the shell |
| GNU coreutils, `grep`, `sed`, `gawk` | text processing |
| `shellcheck`, `shfmt` | linting and formatting |
| `bats` (bats-core) | testing scripts |
| `jq` | processing JSON |
| `bashdb` (optional) | a debugger with breakpoints (14) |
| `curl`, `netcat`, `socat`, `ss`, `dig` | networking |
| `openssl`, `gnupg`, `openssh-client` | cryptography from the command line |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `bash/bash.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is Ubuntu 26.04 with bash 5.3, the GNU tools and their man pages, so the same commands work on every host, including macOS, which ships Bash 3.2 and BSD tools. Ubuntu 26.04 replaced GNU coreutils with their Rust rewrite (uutils) by default; the image swaps the GNU versions back (`ls --version` says `GNU coreutils`).
- [bashdb](https://github.com/Trepan-Debuggers/bashdb), the debugger of exercise 14, is no longer packaged by Ubuntu, so the image builds it. In VS Code, the **Bash Debug** extension has its own copy, and the workspace's launch configuration debugs the open script with breakpoints.

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install bash coreutils grep sed gawk shellcheck shfmt bats jq curl \
                 netcat-openbsd socat iproute2 bind9-dnsutils \
                 openssl gnupg openssh-client
```

**Fedora**

```sh
sudo dnf install bash coreutils grep sed gawk ShellCheck shfmt bats jq curl \
                 netcat socat iproute bind-utils openssl gnupg2 openssh-clients
```

**macOS** (Homebrew)

macOS ships Bash 3.2 and BSD tools. Install the GNU versions; the exercises assume them:

```sh
brew install bash coreutils grep gnu-sed gawk shellcheck shfmt bats-core jq netcat socat gnupg
# Use the new bash: run scripts with #!/usr/bin/env bash, and keep Homebrew first in PATH.
```

### Check your setup

```sh
bash --version | head -1     # 5.x
shellcheck --version && shfmt --version && bats --version
```

### The tests

Each `solution/` has its tests, written for [bats](https://bats-core.readthedocs.io) (exercise 17 explains it). Run them on **your** scripts by saying in which folder they are:

```sh
DIR=~/scratch/tidy bats 01-shell-basics/solution/tidy.bats
```

Without `DIR`, they test the reference solution. All the scripts pass `shellcheck`, and are formatted with `shfmt`, which reads the style from [`.editorconfig`](.editorconfig). [`.shellcheckrc`](.shellcheckrc) has the options of `shellcheck`.

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | [Shell basics](01-shell-basics/theory.md) | commands, navigation, files and permissions, globs and braces, uncomfortable names, help and `man` |
| 02 | [Variables and quoting](02-variables-and-quoting/theory.md) | assignment, the environment, word splitting, kinds of quotes, `"$@"`, shellcheck |
| 03 | [Expansions](03-expansions/theory.md) | parameter, command, arithmetic, brace and tilde expansion, default values, `printf` |
| 04 | [Conditionals and tests](04-conditionals-and-tests/theory.md) | `if`, `[[ ]]`, `(( ))`, `case`, string and file tests, regular expressions, validating input |
| 05 | [Loops](05-loops/theory.md) | `for`, `while`, `until`, reading files line by line, pipes and subshells, retrying a command |
| 06 | [Functions](06-functions/theory.md) | arguments, `local`, return values, references, libraries with `source`, the shape of a script |
| 07 | [Arrays](07-arrays/theory.md) | indexed and associative arrays, `mapfile`, building commands, counting, passing arrays to functions |
| 08 | [Exit codes and strict mode](08-exit-codes-and-strict-mode/theory.md) | exit codes, `set -euo pipefail` and its pitfalls, `ERR` traps, all-or-nothing changes |
| 09 | [Redirection and pipes](09-redirection-and-pipes/theory.md) | file descriptors, the order of redirections, groups, here documents, process substitution |
| 10 | [Text processing](10-text-processing/theory.md) | `grep`, regular expressions, `sed`, `awk`, `sort`, `uniq`, `cut`, `jq` |
| 11 | [Processes and job control](11-processes-and-job-control/theory.md) | background jobs, `wait`, running in parallel with a limit, `xargs -P`, subshells, time limits, `flock` |
| 12 | [Traps and signals](12-traps-and-signals/theory.md) | `trap`, cleanup on exit, temporary files, a service that stops and reloads, atomic replacement |
| 13 | [Argument parsing](13-argument-parsing/theory.md) | `getopts`, long options, `--`, subcommands, help and usage messages |
| 14 | [Debugging](14-debugging/theory.md) | `shellcheck`, `set -x` and `PS4`, `trap ... DEBUG`, call traces, `bashdb`, profiling |
| 15 | [Networking](15-networking/theory.md) | `curl`, `/dev/tcp`, `nc`, `socat`, a tiny HTTP client and server |
| 16 | [Cryptography from the command line](16-cryptography/theory.md) | `sha256sum`, signatures with `ssh-keygen`, `gpg` and `openssl`, encryption with a password, certificates, TOTP |
| 17 | [Testing with bats](17-testing-with-bats/theory.md) | `@test`, `run`, setup/teardown, faking commands, mutation testing |
| 18 | [Capstone](18-capstone/theory.md) | encrypted backups with rotation: several files, configuration, safe deletion, tests |
