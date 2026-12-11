# Bash

> **Status: planned.** This README lists the dependencies and the planned exercises. The exercises will follow the same layout as the [C guide](../c/README.md), with scripts and their bats tests in each `solution/`.

A guide to Bash 5 scripting: the shell's syntax and expansions, writing robust scripts, text processing, processes and signals, networking and cryptography from the command line, linting with shellcheck, testing with bats, and debugging.

## Dependencies

| Tool | Used for |
|------|----------|
| `bash` ≥ 5 | the shell |
| GNU coreutils, `grep`, `sed`, `gawk` | text processing |
| `shellcheck`, `shfmt` | linting and formatting |
| `bats` (bats-core) | testing scripts |
| `jq` | processing JSON |
| `curl`, `netcat` | networking |
| `openssl`, `gnupg`, `openssh-client` | cryptography from the command line |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `bash/bash.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is Ubuntu 26.04 with bash 5.3, the GNU tools and their man pages, so the same commands work on every host, including macOS, which ships Bash 3.2 and BSD tools. Ubuntu 26.04 replaced GNU coreutils with their Rust rewrite (uutils) by default; the image swaps the GNU versions back (`ls --version` says `GNU coreutils`).
- bashdb is no longer packaged by Ubuntu. The workspace's **Bash Debug** extension bundles it, and its launch configuration debugs the open script with breakpoints.

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install bash coreutils grep sed gawk shellcheck shfmt bats jq curl \
                 netcat-openbsd openssl gnupg openssh-client
```

**Fedora**

```sh
sudo dnf install bash coreutils grep sed gawk ShellCheck shfmt bats jq curl \
                 nmap-ncat openssl gnupg2 openssh-clients
```

**macOS** (Homebrew)

macOS ships Bash 3.2 and BSD tools. Install the GNU versions; the exercises assume them:

```sh
brew install bash coreutils grep gnu-sed gawk shellcheck shfmt bats-core jq netcat gnupg
# Use the new bash: run scripts with #!/usr/bin/env bash, and keep Homebrew first in PATH.
```

### Check your setup

```sh
bash --version | head -1     # 5.x
shellcheck --version && shfmt --version && bats --version
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | Shell basics | commands, navigation, globbing, help and `man` |
| 02 | Variables and quoting | assignment, single vs double quotes, word splitting |
| 03 | Expansions | parameter, command, arithmetic, brace and tilde expansion |
| 04 | Conditionals and tests | `if`, `[[ ]]`, `case`, string and file tests |
| 05 | Loops | `for`, `while`, `until`, reading files line by line |
| 06 | Functions | arguments, `local`, return values, libraries with `source` |
| 07 | Arrays | indexed and associative arrays, `mapfile` |
| 08 | Exit codes and strict mode | `$?`, `set -euo pipefail` and its pitfalls, `||`/`&&` |
| 09 | Redirection and pipes | file descriptors, here documents, process substitution |
| 10 | Text processing | `grep`, `sed`, `awk`, `sort`, `uniq`, `cut`, `jq` |
| 11 | Processes and job control | background jobs, `wait`, `xargs -P`, subshells |
| 12 | Traps and signals | `trap`, cleanup on exit, temporary files |
| 13 | Argument parsing | `getopts`, long options, usage messages |
| 14 | Debugging | `bash -x`/`set -x`, `PS4`, `trap ... DEBUG`, shellcheck, bashdb |
| 15 | Networking | `curl`, `/dev/tcp`, `nc`, a tiny HTTP client and server |
| 16 | Cryptography from the command line | `sha256sum`, `openssl`, `gpg`, `ssh-keygen` |
| 17 | Testing with bats | tests, setup/teardown, mocking commands |
| 18 | Capstone | a robust, tested automation script (backups with encryption and rotation) |
