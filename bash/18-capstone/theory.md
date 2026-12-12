# 18 · Capstone: backups that can be trusted

## Goals

- Organize a program of several files in Bash.
- Design for the day when something fails, and not only for the day when everything works.
- Put together almost all of the previous exercises.

This chapter has little new syntax. It is about decisions.

## When Bash, and when not

Bash is good at connecting programs: here, `tar`, `gpg`, `sha256sum` and `date` do the work. It is bad at data structures, calculations, and long programs. If you need arrays of arrays, or more than some hundreds of lines, use Python.

## Several files

```
backup.sh            options, commands
lib/common.bash      messages, errors, the lock
lib/config.bash      reads and checks the configuration
lib/archive.bash     how a backup is stored: create, verify, extract, delete
lib/rotation.bash    which ones are no longer needed
test/*.bats
```

- `backup.sh` finds `lib/` from its own place, `${BASH_SOURCE[0]}`, after solving the links. So it works from any folder.
- The files of `lib/` only define functions. Loading them does nothing, so a test can load one alone.
- `rotation.bash` only turns text into text. The most delicate decision, what to delete, can be tested with a hundred dates, without creating any file.
- Only `archive.bash` knows the names of the files.

Bash has no modules. All the functions share the names, so a prefix helps: `archive_create`, `config_load`.

## What can go wrong with a backup

| What | What the design does |
|------|----------------------|
| `tar` fails in the middle of a pipeline | look at `PIPESTATUS`, all of it |
| it is interrupted: Ctrl-C, or a power cut | write `NAME.partial`, `sync`, and then `mv`. What has its final name is complete |
| the new one is not good, and the old ones have been deleted | create, **verify**, and only then delete |
| the destination is not mounted | do not create the folder: stop |
| two at the same time | `flock` |
| the configuration has a mistake | an unknown name is an error, and it says the line |
| nobody notices that it has been failing for months | exit codes, errors on stderr, and `-q` for `cron`, which sends an email if there is output |
| **it cannot be restored** | `verify` decrypts and reads the whole archive. And try `restore` from time to time |

A backup that has never been restored is only a hope.

### Verify, how much?

The hash says that the file is the one that was written. You can check it anywhere, without the password. But if it was written wrongly, the hash is also "right". Decrypting it, and reading it with `tar`, proves more. Comparing it with the original would prove even more, but the files may have changed since.

## Rotation

Keeping everything fills the disk. Keeping the last 7 does not help if you discover after a month that a file was damaged. So keep many recent ones, and few old ones: for example, the last of each one of 7 days, 4 weeks and 12 months. Some serve for two periods at once.

Only the periods **that have a backup** count. If the computer was off for a year, "older than 12 months" would delete everything.

## Deleting, carefully

```sh
rm -rf -- "$DEST/$name"         # what if DEST and name are empty?
rm -f  -- "${DEST:?}/${name:?}" # it stops the script
```

Other precautions that are cheap: delete only files with a precise pattern, never a whole folder; have `--dry-run`; and do not restore on top of anything.

## The password

With encryption, losing the password is losing the backups. Keep a copy that is not on the same computer. Do not put it in the configuration file, which you will end up sharing one day, but in its own file, which only you can read. The program checks its permissions, as `ssh` does.

## Running it every day

With `cron`, `crontab -e`:

```
0 2 * * * /home/ana/bin/backup.sh -q run
```

Remember that `cron` has a short `PATH`, and no terminal. A systemd timer, with `Persistent=true`, also runs it later if the computer was off at two in the morning.

## Debugging tips

- `bash -x backup.sh run 2> trace`, with the `PS4` of exercise 14.
- Put a fake `tar` first in `PATH`, with `exit 2`, and look at what is left in the folder.
- `env -i HOME="$HOME" PATH=/usr/bin:/bin ./backup.sh run` is similar to `cron`.

## Further reading

- [restic](https://restic.net) and [BorgBackup](https://www.borgbackup.org): real tools, which store only what has changed. Use one of them for your own data
- `man tar`, "RETURN VALUE"; `man systemd.timer`
- The 3-2-1 rule: three copies, in two kinds of media, one of them in another place
