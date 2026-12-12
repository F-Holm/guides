# 18 · Capstone: encrypted backups with rotation

## Dependencies

- `bash` ≥ 5, GNU coreutils, GNU `tar`, `gzip`, `flock`, `gnupg`: `sudo apt install gnupg` (Debian/Ubuntu), `sudo dnf install gnupg2` (Fedora)
- `bats` and `shellcheck`: `sudo apt install bats shellcheck` (Debian/Ubuntu), `sudo dnf install bats ShellCheck` (Fedora)
- macOS lacks several of these: use the dev container

## Goal

Write `backup.sh`, a tool for encrypted backups that you could trust with your files.

```console
$ ./backup.sh run
06:01:35 creating backup-2026-12-12T060135Z
06:01:35 ready: backup-2026-12-12T060135Z (239)
$ ./backup.sh list
backup-2026-12-12T060137Z       239
$ ./backup.sh verify
06:01:37 ok: backup-2026-12-12T060137Z
$ ./backup.sh restore latest /tmp/back
06:01:37 restored backup-2026-12-12T060137Z in /tmp/back
```

## Requirements

### Commands

1. **`run`** creates `DEST/backup-YYYY-MM-DDTHHMMSSZ.tar.gz.gpg` (in UTC), and the same name with `.sha256`, in the format of `sha256sum`. It checks the new one, and then deletes those that are no longer needed.
2. **`list`** prints the names and the sizes, from the oldest to the newest.
3. **`verify [NAME]`** checks the hash, and that it decrypts to the end. Without a name, all of them. It prints `DAMAGED: NAME` on stderr for each bad one, and the code is 1.
4. **`restore NAME|latest DIR`** checks the backup, and extracts it in a folder that does not exist, or is empty. In any other case, it touches nothing.
5. **`prune`** only deletes the old ones. With `-n`, `--dry-run`, it prints `would delete NAME`, and deletes nothing.

Options: `-c FILE`, `-q` (only warnings and errors) and `--help`. Exit codes: 0, 1 for failures, 2 for a wrong use or configuration, and 3 if another backup is running in the same destination.

### Configuration

6. It reads `~/.config/backup.conf`, with the format of [`backup.conf.example`](solution/backup.conf.example). `source` and `exclude` can be repeated. It is **read, and not run**.
7. These are errors, with the code 2: a name that is unknown, with the number of the line; a value that is missing or wrong; a source that does not exist, or is relative; a destination that does not exist, or is inside a source; and a password that other users can read.

   ```console
   $ ./backup.sh run; echo "code $?"
   backup.sh: /home/dev/.config/backup.conf:4: unknown name: keep_dayly
   code 2
   ```

### Safety

8. If anything fails, or a signal arrives, the previous backups stay as they were, and no half-written file is left. Those left by a power cut are deleted in the next run.
9. The password never appears in the arguments of a process. The backups can only be read by their owner, and can be opened without your program, with `gpg` and `tar`.

### Rotation

10. It keeps the last backup of each one of the last `keep_daily` days, `keep_weekly` weeks (from Monday) and `keep_monthly` months **that have a backup**, and always the newest.

## Suggested order

1. The rotation, as a function that reads names and writes names: `rotation_expired DAILY WEEKLY MONTHLY`, in `lib/rotation.bash`. With its own tests.
2. The configuration.
3. `run` without encryption, then with it; `verify`, `restore`, and finally `prune`.

## How to check it

```console
$ DIR=~/scratch/backup bats /path/to/guides/bash/18-capstone/solution/test/backup.bats
$ bats /path/to/guides/bash/18-capstone/solution/test
test/backup.bats
 ✓ run and restore: there and back
 ✓ run: without this program, the backups can be opened too
 ✓ run: the old ones are deleted after a good one
 ✓ run: if tar fails, nothing is deleted, and nothing is left halfway
 ✓ run: the same if gpg fails
 ✓ run: a file that changes meanwhile is only a warning
 ✓ run: TERM in the middle, and what a power cut left
 ✓ run: only one at a time
 ✓ verify: finds a change
 ✓ verify: with another password
 ✓ restore: never on top of something
 ✓ prune: with --dry-run, and without
 ✓ configuration: mistakes have the code 2, and say where
 ✓ configuration: it is data, and not code
 ✓ wrong uses
test/rotation.bats
 ✓ rotation: nothing, and one
 ✓ rotation: days
 ✓ rotation: the last one of each day
 ✓ rotation: weeks, from Monday to Sunday
 ✓ rotation: months
 ✓ rotation: all together, and one can serve for two
 ✓ rotation: gaps do not count
 ✓ rotation: the newest always stays

23 tests, 0 failures
$ shellcheck -x backup.sh
```

The first one tests your program. The second, the reference solution, which is in [`solution/`](solution), and starts in [`backup.sh`](solution/backup.sh).

## Questions

1. Why is the new backup verified **before** the rotation? Think of a disk that is almost full.
2. What happens if the clock of the computer jumps ten years into the future for a day?
3. Someone with access to the destination, but without the password, cannot read the backups. What can they do? How would you protect yourself from a program that encrypts all your disks?
4. Delete a file in a source, make a backup for each day of a month with a false `date`, and look for it. How long would it take for it to be lost for ever?

## Stretch goals

- Incremental backups, with `tar --listed-incremental`. How does the rotation change?
- Copy each backup to another computer, with `rsync` or `scp`, and verify it there.
- Encrypt with a public key: the computer that makes the backups cannot read them.
- Run your own tests with mutants, as in exercise 17.
