# 01 · Shell basics

## Goals

- Understand what the shell does with a line before any program runs.
- Move around, and handle files, including those with uncomfortable names.
- Use globs and braces.
- Find the documentation of any command.

## What a shell is

Bash is a program that reads lines, and runs other programs. The first word is the command, and the others are its **arguments**:

```console
$ ls -l photos
```

Bash separates the line into words at the spaces, expands what has a special meaning (`*`, `$`, `~`), finds the program `ls`, and runs it with two arguments, `-l` and `photos`. `ls` never sees the original line. What an option such as `-l` means is the program's business, not Bash's.

Not all commands are programs:

```console
$ type cd ls if
cd is a shell builtin
ls is /usr/bin/ls
if is a shell keyword
```

Bash finds programs in the folders of the variable `PATH`, in order. The current folder is not one of them, so run a script that is here with `./script.sh`.

## Moving around

| | |
|---|---|
| `pwd` | where am I |
| `cd docs`, `cd ..`, `cd /etc` | a relative path, the parent, an absolute path |
| `cd`, `cd -` | your home folder (`~`), the previous folder |
| `ls -la` | everything, including hidden files, with details |

A path that starts with `/` is absolute. Any other is relative to the current folder. `.` is the current folder. Names that start with a dot are hidden: `ls` and `*` do not show them.

## Files and folders

| | |
|---|---|
| `mkdir -p a/b/c` | create folders, with the ones in between |
| `cp FILE COPY`, `cp -r DIR COPY` | copy |
| `mv OLD NEW`, `mv FILE... DIR/` | rename, or move |
| `rm FILE`, `rm -r DIR` | delete. **There is no bin** |
| `touch FILE` | create an empty file, or update its date |
| `cat`, `less`, `head -n 3`, `tail -f` | look at the contents: everything, by pages, the start, the end as it grows |
| `wc -l`, `du -sh`, `file` | count lines, size of a folder, what kind of file |
| `find . -name '*.log'` | search in subfolders |

`cp` and `mv` overwrite without asking. Use `-i` to be asked, or `-n` to never overwrite.

### Permissions

```console
$ ls -l run.sh
-rwxr-xr-- 1 ana devs 120 Dec 12 05:14 run.sh
```

After the type (`-`, `d` for a folder, `l` for a link) come three groups of three: the owner, the group, and the others. `r` reads, `w` writes, and `x` executes; in a folder, `x` is the permission to enter. `chmod u+x run.sh` adds, `go-r` removes, and `go=` removes everything. In numbers, r = 4, w = 2 and x = 1, so `chmod 640` is `rw-r-----`.

## Globs

The shell replaces a pattern with the names of the files that match, sorted:

| Pattern | Matches |
|---------|---------|
| `*` | any text, except a `/` |
| `?` | exactly one character |
| `[abc]`, `[0-9]`, `[!0-9]` | one character of the list, or not of the list |
| `**` | also through folders, after `shopt -s globstar` |

```console
$ ls
a.txt
b.txt
c10.log
c2.log
docs
my file.txt
$ echo *.txt
a.txt b.txt my file.txt
$ echo ?.txt
a.txt b.txt
$ echo c[0-9].log
c2.log
$ printf '<%s>\n' *.txt
<a.txt>
<b.txt>
<my file.txt>
```

The last example shows the arguments one by one: a name with a space is a single one. `echo` hides it.

`echo` before a dangerous command shows what it would do: `echo rm *.txt`.

If **nothing** matches, Bash leaves the pattern as it is:

```console
$ echo *.zip
*.zip
$ rm *.zip
rm: cannot remove '*.zip': No such file or directory
```

**Braces** are not globs. They create text, and the files do not need to exist:

```console
$ echo {a,b}.zip photo{1..3}.jpg
a.zip b.zip photo1.jpg photo2.jpg photo3.jpg
$ mkdir -p project/{src,docs,test}
$ cp config.ini{,.bak}              # cp config.ini config.ini.bak
```

## Uncomfortable names

A file name can contain anything, except `/` and the zero byte: spaces, `*`, `?`, newlines, or a `-` at the beginning.

| Name | Write |
|------|-------|
| `my file.txt` | `"my file.txt"`, or `my\ file.txt` |
| `what?.txt` | `'what?.txt'`: inside quotes, `?` is a normal character |
| `-v.txt` | `./-v.txt`, or `-- -v.txt`: `--` ends the options |

Let the shell do the work: type the first letters, and press Tab.

## Help

| | |
|---|---|
| `man ls` | the manual of a program. `/word` searches, `n` goes to the next one, `q` quits |
| `help cd` | the same, for commands of Bash itself |
| `ls --help` | a summary |
| `man bash` | all of Bash, in one very long page |
| `apropos copy` | search in the titles of the manuals |

The manual has sections: `man 1 printf` is the command, and `man 3 printf`, the C function.

## At the keyboard

| Keys | |
|---|---|
| Tab, Tab Tab | complete, list the options |
| Ctrl-R | search in the history |
| Ctrl-A, Ctrl-E | start and end of the line |
| Ctrl-W, Ctrl-U | delete a word, delete the line |
| Alt-. | the last argument of the previous command |
| Ctrl-C, Ctrl-D | interrupt the program, end of the input |

## A script

A file with commands:

```sh
#!/usr/bin/env bash
# Comments start with a #
cd downloads || exit 1
ls -l
```

```console
$ chmod +x list.sh
$ ./list.sh
```

The first line, the *shebang*, says which program interprets the file. `env bash` finds the Bash that comes first in the `PATH`, which matters on macOS. `|| exit 1` means "and if it fails, stop": without it, the following commands would act on the wrong folder.

## Debugging tips

- `command not found`: a typing error, a program that is not installed, or not in the `PATH`.
- `Permission denied` when running a script: `chmod +x`.
- `No such file or directory` for a script that is there: the program in its shebang does not exist, or the file has Windows line endings. `file script.sh` says so.
- `printf '<%s>\n' ARGUMENTS` shows exactly what a command would receive.

## Common pitfalls

- `rm -rf $dir/*` with an empty `dir`. It becomes `rm -rf /*`.
- Spaces around a name: `rm -r photos /` is two arguments.
- `[a-z]` and upper case. Depending on the language of the system, it may include some capitals.
- `ls *.txt` when nothing matches is an error about a file called `*.txt`.

## Further reading

- `man bash`, the sections "Pathname Expansion" and "Brace Expansion"
- The GNU Bash manual: gnu.org/software/bash/manual
- [mywiki.wooledge.org/BashGuide](https://mywiki.wooledge.org/BashGuide)
