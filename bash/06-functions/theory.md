# 06 · Functions

## Goals

- Define functions, with arguments and local variables.
- Return results: an exit code, text, or a variable of the caller.
- Put functions in a library, and load it with `source`.
- Organize a script so that it can be tested.

## A function is a command

```console
$ greet() { echo "Hello, ${1:-you}"; }
$ greet Ana
Hello, Ana
$ greet
Hello, you
```

It is called like any other command, without parentheses or commas. Its arguments are `$1`, `$2`, `"$@"`, `$#`, as in a script. It must be defined **before** it is called. Functions come before programs with the same name; `command ls` avoids that.

The definition can also have the word `function`, but `name() { ...; }` works in every shell.

## Variables are global, unless you say otherwise

```console
$ f() { x=2; local y=3; }
$ x=1; y=1
$ f
$ echo "$x $y"
2 1
```

Use `local` for all the variables of a function, also those of its loops. A forgotten one can destroy the caller's `i`.

`local` variables are visible in the functions that this one calls, which is called *dynamic scope*:

```console
$ outer() { local v=1; inner; echo "$v"; }
$ inner() { v=2; }
$ outer
2
```

## Returning

There are three ways.

**The exit code**, for yes or no. It is that of the last command, or that of `return N`, from 0 to 255:

```sh
is_even() { (($1 % 2 == 0)); }
if is_even 4; then echo yes; fi
```

`return 300` returns 44. Do not use it for numbers. And `exit` ends the whole script, not the function.

**Text on stdout**, captured with `$(...)`:

```sh
extension() { printf '%s\n' "${1##*.}"; }
e=$(extension photo.jpg)
```

Everything that the function prints is part of the result, so messages must go to stderr: `echo "..." >&2`. The function runs in a subshell: the variables that it changes are lost, and `exit` only leaves the `$( )`.

**A variable of the caller**, by its name, with a reference:

```console
$ f() { local -n ref=$1; ref=changed; }
$ z=1; f z; echo "$z"
changed
```

It is fast, and can return several values, or an array. The name of the reference must not be the same as that of the caller's variable: hence names such as `_ref`.

### `local` hides the failure

```console
$ f() { local v; v=$(false); echo $?; local w=$(false); echo $?; }
$ f
1
0
```

In `local w=$(false)`, `$?` is the exit code of `local`, which succeeded. Declare first, and assign in another line, whenever the failure matters.

## Libraries

`source FILE` (or `. FILE`) runs the file **in the current shell**: its functions and variables stay.

```sh
source "${BASH_SOURCE[0]%/*}/lib.bash" || exit 1
```

`BASH_SOURCE[0]` is the path of the file where the line is. A plain `source lib.bash` would look in the `PATH` and in the folder from which the user runs the script. A library has no shebang and no execute permission, and only defines things.

## The shape of a script

```sh
#!/usr/bin/env bash
# What it does, and how to call it.

helper() { ...; }

main() {
    local ...
    helper "$1"
}

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    main "$@"
fi
```

- The order of the functions does not matter, since nothing runs until the end.
- Bash reads the whole file before starting, so editing a script while it runs does not break it. Normally, Bash reads it bit by bit.
- The last `if` is false when the file is loaded with `source`, so a test can load it and call `helper` alone.

## Subshells

Parentheses run commands in a copy of the shell. Changes to the folder, the variables and the options disappear at the end:

```console
$ f() { (cd / && pwd); pwd; }
$ f
/
/home/ana
```

## Debugging tips

- `type greet` or `declare -f greet` print the definition that Bash has.
- `${FUNCNAME[*]}` is the chain of calls, from the current function to `main`.
- `caller` prints the line from which a function was called.
- `trap - ERR` and others are not inherited by functions, unless you use `set -E` (exercise 12).

## Common pitfalls

- Messages on stdout in a function whose output is captured.
- A function called `test`, or like another command that you need.
- `{` without a space after it, or without a `;` before `}` in a single line.
- Recursion in Bash. It works, and it is very slow.
- Assuming that a function that finishes with `[[ ... ]] && something` succeeds. If the condition is false, its exit code is 1.

## Further reading

- `man bash`, "FUNCTIONS"; `help local`, `help declare`, `help source`
- The Google Shell Style Guide: google.github.io/styleguide/shellguide.html
