# 07 · Arrays

## Goals

- Keep lists in arrays, and pass them without breaking anything.
- Build a command step by step.
- Count and look up with associative arrays.
- Read lines, fields and sorted results into an array.

## Indexed arrays

```console
$ a=(one "two three" four)
$ echo "${a[1]} ${#a[@]}"                # an element, and how many there are
two three 3
$ printf '<%s>' "${a[@]}"; echo          # all the elements, each as one word
<one><two three><four>
```

| | |
|---|---|
| `a+=(five six)` | add at the end |
| `a[0]=new`, `unset 'a[0]'` | change, delete |
| `"${a[-1]}"` | the last one |
| `"${a[@]:1:2}"` | two elements, from position 1 |
| `"${!a[@]}"` | the indexes |
| `"${a[*]}"` | all in **one** word, joined with the first character of `IFS` |

`"${a[@]}"` with its quotes is for arrays what `"$@"` is for arguments. Without quotes, the elements are split and expanded.

Without an index, `$a` is only the first element. It is a common mistake, and it gives no error.

Deleting leaves a hole. The other elements keep their indexes:

```console
$ unset 'a[0]'; declare -p a
declare -a a=([1]="two three" [2]="four")
$ a=("${a[@]}")                          # a copy without holes
```

### On all the elements

The expansions of exercise 03 work on each element:

```console
$ b=(x.jpg y.jpg)
$ echo "${b[@]%.jpg}" "${b[@]/#/img-}"
x y img-x.jpg img-y.jpg
```

## Building a command

Options in a text variable break as soon as one contains a space. In an array, each one is a word:

```sh
options=(-l --time-style=long-iso)
[[ $all == yes ]] && options+=(-a)
[[ -n $pattern ]] && options+=(--ignore="$pattern")
ls "${options[@]}" "$dir"
```

An empty array gives no arguments at all, which is what you want for something optional.

## Reading into an array

| | |
|---|---|
| `files=(*.txt)` | the names that match |
| `mapfile -t lines < file` | the lines. `-t` removes the newlines |
| `mapfile -t lines < <(command)` | the output of a command, by lines |
| `mapfile -d '' -t files < <(find . -print0)` | names, separated by zeros |
| `IFS=, read -ra fields <<< "$line"` | the fields of a line |

```console
$ IFS=, read -ra f <<< "x,y z,,w"; declare -p f
declare -a f=([0]="x" [1]="y z" [2]="" [3]="w")
```

`a=($(command))` is a mistake: it splits at the spaces, and expands globs.

Bash does not sort. Print, sort, and read again:

```console
$ mapfile -t s < <(printf '%s\n' 10 9 2 | sort -n); echo "${s[@]}"
2 9 10
```

## Associative arrays

The keys are texts. They must be declared with `-A`:

```console
$ declare -A age=([ana]=30 ["luis m"]=41)
$ echo "${age[ana]} ${#age[@]}"
30 2
$ for k in "${!age[@]}"; do echo "$k -> ${age[$k]}"; done
luis m -> 41
ana -> 30
$ [[ -v age[zoe] ]] || echo "no zoe"
no zoe
```

They have **no order**. `-v` says whether a key exists, which is not the same as having an empty value. To use one as a set, give every key the value 1.

To count:

```console
$ declare -A n; for w in x y x; do ((n[$w] += 1)); done; declare -p n
declare -A n=([y]="1" [x]="2" )
```

Without `declare -A`, Bash creates an indexed array. The text becomes an arithmetic expression, where a variable that does not exist is 0, and all the keys end up in the same place:

```console
$ for w in x y x; do ((m[$w] += 1)); done; declare -p m
declare -a m=([0]="3")
```

There are no arrays of arrays. Use keys with two parts, `grid[$x,$y]`, or another language.

## Arrays and functions

Pass the elements, `f "${a[@]}"`, or the name, with a reference:

```console
$ f() { local -n arr=$1; arr+=(new); }
$ x=(); f x; declare -p x
declare -a x=([0]="new")
```

An array cannot be exported to other programs.

## Debugging tips

- `declare -p array` shows everything: the type, the indexes and the exact values.
- `printf '<%s>\n' "${a[@]}"`, one per line.
- `unbound variable` with an empty array and `set -u` only happens in Bash 4.3 and older.

## Common pitfalls

- `"${a[@]}"` inside a longer string: `"files: ${a[@]}"` is several words. Use `[*]` in messages.
- `unset a[0]` without quotes: it is a glob, and may match a file called `a0`.
- `declare` inside a function creates a local variable. Use `declare -g` for a global one.
- An index that comes from outside, in an indexed array, is evaluated as arithmetic. Check that it is a number.

## Further reading

- `man bash`, "Arrays"; `help mapfile`, `help declare`
- [mywiki.wooledge.org/BashGuide/Arrays](https://mywiki.wooledge.org/BashGuide/Arrays)
