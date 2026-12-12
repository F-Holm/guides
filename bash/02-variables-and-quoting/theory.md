# 02 · Variables and quoting

## Goals

- Create variables, and know who can see them.
- Understand the two things that Bash does with an unquoted variable: splitting and globbing.
- Choose between `"..."`, `'...'`, `$'...'` and `\`.

Most bugs in shell scripts are missing quotes. The rule is short: **put every `$something` inside double quotes**, unless you have a reason not to.

## Variables

```console
$ name=Ana
$ echo "Hello, $name"
Hello, Ana
$ name = Ana
bash: name: command not found
```

There are no spaces around the `=`. With them, `name` is a command, and `=` is its first argument.

All values are text. `+` does not add:

```console
$ n=5; n=$n+1; echo "$n"
5+1
```

(Arithmetic is `$((n + 1))`: exercise 03.)

Braces mark where the name ends. A variable that does not exist is empty, without any error:

```console
$ echo "$nameX|${name}X"
|AnaX
```

| | |
|---|---|
| `readonly PI=3` | it cannot change |
| `unset name` | delete it |
| `declare -p name` | show exactly what it contains, ready to paste |

### The output of a command

`$(command)` is replaced with what the command prints, without the newlines at the end:

```sh
today=$(date +%F)
files=$(ls | wc -l)
```

### The environment

A variable belongs to the shell. To give it to the programs that you run, export it:

```console
$ bash -c 'echo "[$name]"'
[]
$ export name
$ bash -c 'echo "[$name]"'
[Ana]
$ LANG=es_AR bash -c 'echo "$LANG"'        # only for this command
es_AR
```

The programs receive a **copy**. Nothing that a script does to its variables, or to its current folder, affects the shell that started it.

By convention, exported variables are in capitals, and the others in lower case. So you will not overwrite `PATH` or `HOME` by accident.

## What happens without quotes

Bash takes the value of an unquoted `$variable` and:

1. **splits** it into words at the spaces, tabs and newlines;
2. treats each word as a **glob**.

```console
$ file="my file.txt"
$ ls $file
ls: cannot access 'my': No such file or directory
ls: cannot access 'file.txt': No such file or directory
$ ls "$file"
my file.txt
```

```console
$ x="a   b *"
$ echo $x
a b a.txt my file.txt
$ echo "$x"
a   b *
```

With an **empty** variable, the argument disappears completely. This is why `[ $x = yes ]` fails with a syntax error if `x` is empty.

```console
$ empty=""
$ printf '<%s>\n' $empty "$empty"
<>
```

The exceptions, where the value is neither split nor expanded: assignments (`a=$b`), and inside `[[ ]]` and `case` (exercise 04). Quotes there do no harm.

## The kinds of quotes

| | Expands | For |
|---|---|---|
| `"..."` | `$`, `` ` ``, `\` | almost everything |
| `'...'` | nothing | fixed text: programs for `awk` or `sed`, patterns |
| `$'...'` | `\n`, `\t`, `\'`... | special characters |
| `\x` | | one character |

A single quote cannot appear inside single quotes. These three lines print the same:

```sh
echo "it's"
echo 'it'\''s'          # close, an escaped quote, and open again
echo $'it\'s'
```

Quotes can begin and end in the middle of a word. What is between spaces is one argument:

```sh
rm "$dir"/*.txt         # the variable is protected, and the * is still a glob
```

Inside `$(...)`, the quotes start again: `"$(basename "$file")"` is correct.

## The arguments of a script

| | |
|---|---|
| `$1`, `$2`, `${10}` | each one |
| `$#` | how many |
| `"$@"` | all of them, **each as a separate word** |
| `"$*"` | all of them, as a single word |
| `$0` | the name of the script |
| `shift` | drop the first one |

```console
$ cat args.sh
#!/usr/bin/env bash
echo "script $0, $# arguments"
printf '<%s>' "$@"; echo
printf '<%s>' "$*"; echo
printf '<%s>' $*; echo
$ ./args.sh "one two" three
script ./args.sh, 2 arguments
<one two><three>
<one two three>
<one><two><three>
```

`"$@"` is almost always the one that you want.

## `echo` or `printf`?

`echo "$x"` fails with some values: if `x` is `-n`, it prints nothing. `printf '%s\n' "$x"` always works, and repeats its format for each argument. Use `echo` for fixed text.

## Debugging tips

- `printf '<%s>\n' $x "$x"` shows the words one by one.
- `declare -p x` shows spaces, tabs and newlines that you cannot see.
- `bash -x script.sh` prints each command after the expansions (exercise 14).
- **[shellcheck](https://www.shellcheck.net)** finds nearly all of these errors. `SC2086` is the missing quotes. Run it on everything that you write.

## Common pitfalls

- `cd $dir` without quotes, with an empty `dir`: it goes to your home folder, with no error.
- Putting several options in one variable: `opts="-l -a"; ls "$opts"` passes a single strange option. Use an array (exercise 07).
- `'$HOME'` in single quotes.
- `sudo echo text > /etc/file`: the shell opens the file before `sudo` runs. Use `echo text | sudo tee /etc/file`.
- Curly quotes, `“ ”`, copied from a web page or a word processor. For Bash, they are normal letters.

## Further reading

- `man bash`, the sections "QUOTING" and "Word Splitting"
- [mywiki.wooledge.org/Quotes](https://mywiki.wooledge.org/Quotes)
