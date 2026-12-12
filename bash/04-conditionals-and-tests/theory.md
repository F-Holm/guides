# 04 · Conditionals and tests

## Goals

- Understand that a condition is a command, and its exit code the answer.
- Use `[[ ]]` for text and files, and `(( ))` for numbers.
- Choose among many options with `case`.
- Validate input.

## `if` runs a command

Every command ends with an exit code: 0 means success, and anything else, failure. `$?` has the last one. `if` runs a command and looks at it:

```sh
if grep -q hi a.txt; then
    echo "found"
elif [[ -e a.txt ]]; then
    echo "not found"
else
    echo "there is no file"
fi
```

There are no booleans. `true` and `false` are two programs that only end with 0 and with 1. `!` inverts: `if ! grep ...`.

For short cases, `&&` runs the second command if the first one succeeded, and `||`, if it failed:

```sh
[[ -d out ]] || mkdir out
cd out || exit 1
```

`a && b || c` is **not** an if-else: if `b` fails, `c` runs too.

```console
$ true && false || echo "also runs"
also runs
```

## `[[ ]]`: text and files

| Text | |
|------|--|
| `[[ -z $x ]]`, `[[ -n $x ]]` | empty, not empty |
| `[[ $x == abc ]]`, `!=` | equal, different |
| `[[ $x == *.txt ]]` | matches a **glob** (the pattern without quotes) |
| `[[ $x =~ ^[0-9]+$ ]]` | matches a **regular expression** |
| `[[ $x < $y ]]` | comes before, in alphabetical order |

| Files | |
|-------|--|
| `-e`, `-f`, `-d`, `-L` | exists, is a normal file, a folder, a symbolic link |
| `-s` | is not empty |
| `-r`, `-w`, `-x` | I can read it, write it, execute it |
| `a -nt b`, `a -ot b` | newer than, older than |

They combine with `&&`, `||`, `!` and parentheses. The spaces are required: `[[` is a command, so `[[a == b]]` is an error.

All the tests except `-L` follow the links, and talk about the target. A broken link does not "exist":

```console
$ ln -s nowhere broken
$ [[ -e broken ]]; echo $?
1
$ [[ -L broken ]]; echo $?
0
```

### Quotes on the right

```console
$ x="*.txt"
$ [[ a.txt == $x ]] && echo pattern
pattern
$ [[ a.txt == "$x" ]] || echo text
text
```

Without quotes it is a pattern, and with them, literal text.

### Regular expressions

After `=~`, `BASH_REMATCH` has the complete match, and what each pair of parentheses matched:

```console
$ [[ 2026-12-01 =~ ^([0-9]{4})-([0-9]{2})-([0-9]{2})$ ]] && echo "${BASH_REMATCH[1]}"
2026
```

Without `^` and `$`, it is enough if a part matches. Put long expressions in a variable, and use it without quotes: `[[ $value =~ $regex ]]`.

## `(( ))`: numbers

```console
$ [[ 10 < 9 ]] && echo "less, as text"
less, as text
$ ((10 < 9)) || echo "not less, as a number"
not less, as a number
```

Use `((n > 5 && n < 10))` for numbers. In `[[ ]]` there are also `-eq -ne -lt -le -gt -ge`.

Both evaluate text as arithmetic. With `x=abc`, `((x == 0))` is true, because `abc` is a variable that does not exist. So check with a regular expression **first** that it is a number.

## `[ ]`

`[`, or `test`, is older, and an ordinary command. It exists in any shell (`sh`), but variables need quotes, `<` is a redirection, and there are no patterns:

```console
$ x=""; [ $x = yes ]
bash: [: =: unary operator expected
$ x="a b"; [ $x = yes ]
bash: [: too many arguments
```

In a Bash script, use `[[ ]]`. In the tests of this guide there is `[ ]`, which is common in bats, because an old Bash ignores the failure of a `[[ ]]` that is not the last command.

## `case`

It compares a value with globs, in order, and runs the first that matches:

```sh
case $file in
    *.jpg | *.png) echo "picture" ;;
    *.tar.gz)      echo "archive" ;;
    "")            echo "empty" ;;
    *)             echo "something else" ;;
esac
```

It is clearer than a chain of `elif`, and the value does not need quotes.

## Debugging tips

- `[[ ... ]]; echo $?` tries a condition in the terminal.
- `set -x` shows the comparison with the values already replaced.
- `unary operator expected`: an empty variable inside `[ ]`.
- `help test` lists all the operators.

## Common pitfalls

- `[[ $x = 5 ]]` compares text, so `05` is different. `((x = 5))` **assigns**; the comparison is `==`.
- `if [ $(grep x file) ]`. Use `if grep -q x file`.
- `[ -n $x ]` with an empty `x` is true: without its argument, `[ -n ]` only checks that the text `-n` is not empty.
- `$?` after another command, even an `echo`. Save it: `status=$?`.
- Checking that a file exists, and then opening it. It can disappear in between. It is better to open it, and handle the error.

## Further reading

- `help [[`, `help test`, `help case`
- [mywiki.wooledge.org/BashFAQ/031](https://mywiki.wooledge.org/BashFAQ/031): the difference between `[` and `[[`
