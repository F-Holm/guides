# 13 · Argument parsing

## Goals

- Follow the conventions that everybody expects from a command.
- Parse short options with `getopts`.
- Parse long options with a loop.
- Write a help that helps, and useful error messages.

## The conventions

| | |
|---|---|
| `-v`, `--verbose` | an option, short and long |
| `-o FILE`, `-oFILE`, `--output FILE`, `--output=FILE` | an option with a value |
| `-vn` | the same as `-v -n` |
| `--` | the end of the options. Then, `-x` is a file |
| `-` | as a file, stdin or stdout |
| `-h`, `--help` | the help, on **stdout**, with the code 0 |
| wrong use | a message on **stderr**, with the code 2 |

## By hand, for something simple

```sh
(($# == 2)) || { echo "usage: copy.sh FROM TO" >&2; exit 2; }
from=$1 to=$2
```

Or with `${1:?usage: ...}`, which ends the script if the argument is missing.

## `getopts`

It comes with Bash, and understands short options, together or not, with a value or without:

```sh
while getopts :ab:c option; do
    case $option in
        a) all=yes ;;
        b) value=$OPTARG ;;
        c) colour=yes ;;
        :) echo "-$OPTARG needs a value" >&2; exit 2 ;;
        *) echo "unknown option: -$OPTARG" >&2; exit 2 ;;
    esac
done
shift $((OPTIND - 1))
```

- In `:ab:c`, `b:` means that `-b` takes a value. The first `:` asks `getopts` not to print its own messages, and to let you do it.
- `OPTIND` is the position of the next argument. After the `shift`, `"$@"` has what is not an option.
- It ends at the first argument that is not an option, or after `--`. So `cmd file -a` does not see the `-a`.
- In a function, declare `local OPTIND`. Otherwise, the second call continues where the first one ended.

With the arguments `-a -b 5 -cb6 x -a`:

```
a
b 5
c
b 6
rest: x -a
```

It does not know long options.

## A loop for long options

```sh
while (($# > 0)); do
    case $1 in
        -v | --verbose) verbose=yes; shift ;;
        -o | --output)
            (($# >= 2)) || wrong "$1 needs a value"
            output=$2
            shift 2
            ;;
        --output=*) output=${1#*=}; shift ;;
        --) shift; files+=("$@"); break ;;
        -?*) wrong "unknown option: $1" ;;
        *) files+=("$1"); shift ;;
    esac
done
```

It is longer, and clear. It accepts options after the files. It does not understand `-vn` or `-oFILE`, unless you add it. The solution of the exercise does it by rewriting the arguments with `set --`, which replaces `$1`, `$2`...

`-?*` is a dash followed by something, so a lonely `-` counts as a file.

### The program `getopt`

Without the `s`, `getopt` is a program of util-linux which puts the options in order, long ones included:

```console
$ getopt -o o:v -l output:,verbose -n prog -- -vo "a b" --verb file
 -v -o 'a b' --verbose -- 'file'
```

Use it with `args=$(getopt ...) || exit 2; eval set -- "$args"`, and then the loop has only one form for each thing. The `getopt` of macOS is another, older one, which breaks arguments with spaces.

## Subcommands

`git commit`, `docker run`. The first argument chooses a function, and each one parses its own options:

```sh
command=${1-}
shift || true
case $command in
    add | list | rm) "cmd_$command" "$@" ;;
    *) wrong "unknown command: $command" ;;
esac
```

List the valid ones. `"cmd_$command"` with any text would let the user call whatever function they want.

## The help

```
usage: pack.sh [OPTION]... FILE...
Creates a .tar.gz with the files.

  -o, --output FILE     the archive (default: archive.tar.gz)
  -n, --dry-run         print the command, and do not run it
```

`[ ]` is optional, `...` can be repeated, and capitals are for what you have to replace. Say the default values. A good error says what was wrong, with which value, and how to get help. It does not print 40 lines of help that hide the message.

## Configuration

From most to least important: options, environment variables, a configuration file, default values:

```sh
file=${NOTES_FILE:-$HOME/.notes}
```

Passwords must not be arguments: any user can see them with `ps`. Read them from a file, from stdin, or from a variable.

## Debugging tips

- `printf '<%s>' "$@"` at the start of the script shows exactly what arrived.
- `declare -p output files verbose` after the loop.
- `"${command[*]@Q}"` prints an array as a command that you can paste. With an option `--dry-run` that uses it, you can try the script without any danger.

## Common pitfalls

- `case $1 in --output) output=$2; shift 2` without checking that `$2` exists. With `set -e`, the script ends in silence; without it, the loop never ends, because `shift 2` fails and does not move anything.
- Validating too late, when half of the work is done.
- Losing the files with spaces, by keeping them in text and not in an array.
- Ignoring an option that is not known. A `--dry-rum` that deletes everything is a bad surprise.

## Further reading

- `help getopts`; `man getopt`, which has an example
- POSIX, "Utility Syntax Guidelines"; the GNU standards for command line interfaces
- [clig.dev](https://clig.dev): a guide for friendly commands
