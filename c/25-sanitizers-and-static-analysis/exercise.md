# 25 · Exercise: one bug, one tool (at least)

## Dependencies

- `gcc` and `clang` (MSan is clang-only), `make` or `cmake`
- `valgrind`, `clang-tidy`, `cppcheck`. Optional: `clang-tools` (for `scan-build`)

```sh
sudo apt install build-essential clang clang-tidy valgrind cppcheck cmake   # Debian/Ubuntu
sudo dnf install gcc clang clang-tools-extra valgrind cppcheck make cmake   # Fedora
brew install llvm cppcheck cmake       # macOS: no valgrind; TSan/ASan work, MSan does not
```

If sanitizer reports take many seconds to appear, run `export DEBUGINFOD_URLS=` first.

## Goal

The [`starter/`](starter/) folder holds seven programs. Each has one class of bug, and each works fine on simple inputs. For every program, **find the bug with the tools first**, then fix it, and prove that the fix is clean under every tool.

| Program | Try it with | Hint |
|---------|-------------|------|
| `shout` | `shout hello` | heap |
| `history` | `history 1 2 3 4 5` | `realloc` |
| `words` | `printf 'a b\nc\n' \| words` | runs fine, though... |
| `stats` | `stats 2000000000 2000000000`, `stats 1234567` | integers |
| `counter` | `counter` (run it several times) | threads |
| `options` | `options` | the stack |
| `config` | `config /etc/hostname` works. So, where is the bug? | error paths |

The starter's Makefile has one target per tool:

```sh
cd starter
make SAN=address      && build/address/shout hello
make SAN=undefined    && build/undefined/stats 1234567
make SAN=thread       && build/thread/counter
make SAN=memory       && build/memory/options          # clang
make                  && valgrind --leak-check=full build/plain/words < somefile
make analyze | make scan | make tidy | make cppcheck   # static: nothing runs
```

## Tasks

1. For each program, find the bug with at least **one dynamic** and **one static** tool, where possible. Record the tool, the key lines of its report, and your explanation in `NOTES.md`.
2. Build a **matrix**: rows are programs; columns are ASan, UBSan, TSan, MSan, valgrind, `-fanalyzer`, clang `--analyze`, clang-tidy, and cppcheck. Fill each cell with "found" or "-". Explain at least three surprises, such as a tool finding a bug outside its "specialty", or a tool missing an obvious one.
3. `config` contains two bugs that ordinary runs never trigger. Find them statically. Then write an input that makes one of them visible to a dynamic tool. (Can you trigger the other one? What would you need?)
4. `stats` has two different overflows, but UBSan only reports one per run with `-fno-sanitize-recover=all`. Find both.
5. Build `shout` with plain `gcc -O2` and run it with a long argument, on a distribution that enables `_FORTIFY_SOURCE` by default. What happens, and why does the sanitizer build need `-U_FORTIFY_SOURCE`?
6. Fix all seven bugs. Your fixed versions must:
   - keep the documented behavior (see the table below);
   - produce no report from any sanitizer, valgrind, or static analyzer (with the provided `.clang-tidy` configuration);
   - replace `atoi` with `strtol` plus error checking (clang-tidy's `cert-err34-c`).
7. Automate it: a script that runs every tool on every program and prints the matrix. Run it in "must be clean" mode for your fixed code.

## Expected behavior after the fixes

| Command | Output |
|---------|--------|
| `shout hello world` | `HELLO WORLD` |
| `history 5 7 9` | `first value: 5, last value: 9, count: 3` |
| `printf 'a b\nc\n\n x  y z \n' \| words` | `2 1 0 3` |
| `stats 1 2 3` | `sum 6, mean 2.00, hash 0x30` |
| `stats 2000000000 2000000000` | `sum 4000000000, mean 2000000000.00, hash ...` |
| `counter` | `total 4000000 (expected 4000000)`, every time |
| `options` / `options -v -n 3` | `1 repetitions` / `verbose, 3 repetitions` |
| `config FILE` | the first line of FILE; exit status 1 for missing or empty files, and for a first line longer than 254 characters |

## Stretch goals

- Add `-fsanitize=address,undefined` builds and `make test` to a CI workflow (GitHub Actions: see the github guide).
- Find the bug in `counter` with `valgrind --tool=drd` as well, and compare it with helgrind.
- Write a LeakSanitizer suppression file for a leak you decide to accept, and use it through `LSAN_OPTIONS`.
- Run `scan-build make` and browse the HTML report.
- Fuzz `words` with libFuzzer (`clang -fsanitize=fuzzer,address`): write an `LLVMFuzzerTestOneInput` that feeds it lines.
