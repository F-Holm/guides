# 12 · Exercise: a worker that stops well

## Dependencies

- `bash` ≥ 5
- `flock`, from util-linux: included in Linux. On macOS, `brew install flock`
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash coreutils bats-core` (macOS)

## Goal

Write a small service that reacts to signals, and a command that changes a file without ever leaving it half written.

## Requirements

1. **`worker.sh FOLDER`** processes the files in `FOLDER/queue`, in alphabetical order. For each one, it writes `FOLDER/done/NAME`, with its contents in capitals, and deletes the original. Then it waits for more, and looks again every 5 seconds.

   - `TERM` and `INT`: it finishes the current file, does not start another, and ends with the code 0. If it was waiting, it ends at once;
   - `HUP`: it reads `FOLDER/config` again, which can contain `PREFIX=...` (for the names in `done`) and `PAUSE=...` (seconds that each file takes, to try it). If it was waiting, it looks at the queue at once;
   - a file in `done` is always complete: nobody can see half of one;
   - the temporary files are in a folder `FOLDER/tmp.XXXXXX`, which is deleted at the end, for whatever reason;
   - only one works in each folder. The second one ends with the code 1. After a `kill -9`, a new one can start;
   - it logs to stderr what it does. Its configuration line contains `configuration: PREFIX=... PAUSE=...`, and the last one, `bye (CODE)`.

   ```console
   $ ./worker.sh w &
   worker.sh: ready (4711)
   worker.sh: configuration: PREFIX= PAUSE=0
   $ echo hello > w/queue/a; kill -HUP %1
   worker.sh: configuration: PREFIX= PAUSE=0
   worker.sh: done: a
   $ kill %1
   worker.sh: asked to stop
   worker.sh: bye (0)
   ```

2. **`edit.sh FILE COMMAND...`** replaces the file with the output of the command, which reads the file from stdin: `./edit.sh names.txt sort -u`. If the command fails, or a signal arrives, the file does not change, and no temporary file is left. The permissions are kept.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/12-traps-and-signals/solution/traps.bats
traps.bats
 ✓ worker: processes the queue, and stops with TERM
 ✓ worker: while it waits, it stops at once
 ✓ worker: TERM in the middle of a file finishes it, and no other
 ✓ worker: HUP reads the configuration
 ✓ worker: only one for each folder, also after a kill -9
 ✓ edit: changes the file, and keeps its permissions
 ✓ edit: a failure does not change anything
 ✓ edit: nor does a signal

8 tests, 0 failures
```

The references are [`solution/worker.sh`](solution/worker.sh) and [`solution/edit.sh`](solution/edit.sh).

## Questions

1. In the worker, why does a trap with `exit` not fulfil the requirements?
2. Replace the wait by a simple `sleep 5`. Which test fails?
3. After a `kill -9`, the temporary folder stays. Why can nothing in the script avoid it? What could the next worker do?
4. Why must `sleep` not inherit descriptor 9? Remove the `9>&-`, kill the worker with `kill -9` while it waits, and start another.
5. `source config` runs the file. What are the risks, and how would you read it without running it?

## Stretch goals

- Let `USR1` print a summary: how many files it has processed, and since when.
- If a file fails three times, move it to `FOLDER/failed`.
- Run it as a systemd service, with `systemd-run --user`, or in a container, and stop it with `docker stop`.
