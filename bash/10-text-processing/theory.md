# 10 · Text processing

## Goals

- Search with `grep`, change with `sed`, and compute with `awk`.
- Combine small tools in a pipe.
- Process JSON with `jq`.
- Choose the right tool, and not a loop in Bash.

The examples use this file, `people.csv`:

```
ana,30,Rosario
luis,25,Lima
zoe,41,Rosario
```

## The small ones

| | |
|---|---|
| `sort`, `sort -n`, `-r`, `-u` | order as text, as numbers, reversed, without repetitions |
| `sort -t, -k2,2n` | by the second field, separated by commas, as a number |
| `uniq -c` | join **consecutive** equal lines, and count them |
| `cut -d, -f1,3`, `cut -c1-5` | columns by separator, or by position |
| `tr a-z A-Z`, `tr -d '\r'`, `tr -s ' '` | change, delete, squeeze characters |
| `head -n 5`, `tail -n 5`, `tail -n +2` | the first, the last, from the second |
| `paste -sd,` | join all the lines, with commas |
| `column -t -s,` | align a table |
| `comm`, `join` | compare, and cross, two **sorted** files |

The most useful pipe of all counts how many times each thing appears:

```console
$ cut -d, -f3 people.csv | sort | uniq -c | sort -rn
      2 Rosario
      1 Lima
```

`sort` depends on the language: `LC_ALL=C sort` is always the same, and faster.

## `grep`: which lines

```console
$ grep -n Ros people.csv
1:ana,30,Rosario
3:zoe,41,Rosario
$ grep -oE '[0-9]+' people.csv
30
25
41
```

| | |
|---|---|
| `-i`, `-v`, `-w` | ignore the case, lines that do **not** match, whole words |
| `-c`, `-l`, `-q` | count, only the names of the files, nothing (for `if`) |
| `-o` | only the part that matches |
| `-r`, `-A2`, `-B2` | in subfolders, with lines after or before |
| `-F` | the pattern is text, and not a regular expression |
| `-E` | extended regular expressions |

### Regular expressions

| | |
|---|---|
| `.`, `[abc]`, `[^abc]` | any character, one of these, none of these |
| `[[:space:]]`, `[[:digit:]]`, `[[:alnum:]]` | classes |
| `*`, `+`, `?`, `{2,4}` | 0 or more, 1 or more, 0 or 1, from 2 to 4 |
| `^`, `$`, `\b` | start, end, border of a word |
| `(a\|b)` | alternatives, and groups |

They are not globs: `*.txt` as a regular expression does not mean what it seems. Without `-E`, the characters `+ ? { } ( ) |` are normal ones. So use `-E`, in `grep` and in `sed`, and put the pattern in single quotes.

## `sed`: change lines

```console
$ sed -E 's/^([a-z]+),([0-9]+)/\2 \1/' people.csv
30 ana,Rosario
25 luis,Lima
41 zoe,Rosario
$ sed -n '2,3p' people.csv                 # print only lines 2 and 3
$ sed '/luis/d' people.csv                 # delete those that match
```

In `s/PATTERN/REPLACEMENT/`, `\1` is the first group, and `&` is everything that matched. A `g` at the end replaces all the appearances in the line, and not only the first. The separator can be another: `s|/usr|/opt|`.

`-i` changes the file itself. In macOS it is `-i ''`. `-i.bak` works in both, and leaves a copy.

**A variable inside `sed`** is part of the program. `sed "s/x/$value/"` breaks if the value has `/`, `&` or `\`. Escape them, or use `awk`, where `ENVIRON["value"]` is only data.

## `awk`: fields, conditions and sums

A program is a list of `CONDITION { ACTION }`, executed for each line. `$1`, `$2` are the fields, `$0` the line, `NF` the number of fields, and `NR` the number of the line.

```console
$ awk -F, '{print $1}' people.csv
$ awk -F, '$2 > 28 {n++; s += $2} END {printf "%d people, average %.1f\n", n, s/n}' people.csv
2 people, average 35.5
$ awk -F, '{c[$3]++} END {for (k in c) print k, c[k]}' people.csv | sort
Lima 1
Rosario 2
```

- `BEGIN` runs before the first line, and `END` after the last.
- Variables start empty, or 0. Arrays are associative, and `for (k in c)` has no order.
- Without `-F`, any number of spaces and tabs separates the fields.
- Give it a value with `-v limit="$n"`, and not inside the program.
- `sub(/re/, "new", $7)` and `gsub` replace, `length(x)`, `substr(x, 1, 3)`, `split(x, parts, ":")`, `tolower(x)`.

## `jq`: JSON

`grep` and `sed` do not understand JSON: the same data can be written on one line or on ten. `jq` does.

```console
$ cat u.json
{"users":[{"name":"ana","age":30,"tags":["x","y"]},{"name":"luis","age":25,"tags":[]}]}
$ jq -r '.users[] | select(.age > 28) | .name' u.json
ana
$ jq '[.users[].age] | add / length' u.json
27.5
$ jq -r '.users[] | [.name, .age, (.tags | join("|"))] | @csv' u.json
"ana",30,"x|y"
"luis",25,""
```

| | |
|---|---|
| `.a.b`, `.[0]`, `.[]` | a field, an element, all the elements, one by one |
| `\|` | the output of one part is the input of the next |
| `select(CONDITION)`, `map(F)` | filter, apply to each element |
| `[ ... ]`, `{name: .x}` | build an array, an object |
| `.x // "none"` | another value, if it is `null` or is missing |
| `group_by(.x)`, `sort_by(.x)`, `length`, `add` | |
| `-r`, `-c` | texts without quotes, each result on one line |

To **create** JSON, never join texts by hand:

```console
$ jq -n --arg n 'a "b"' '{name: $n}'
{
  "name": "a \"b\""
}
```

## Which one?

| You want to | |
|-------------|--|
| find lines | `grep` |
| replace text | `sed` |
| add up, use columns, combine lines | `awk` |
| JSON, and YAML or XML | `jq`, and [`yq`](https://mikefarah.gitbook.io/yq) |
| CSV with quotes, or more than about 20 lines of `awk` | Python |
| a `while read` loop | only if each line needs to run something in Bash |

## Debugging tips

- Build the pipe step by step, looking at each result with `| head`.
- `cat -A` shows tabs (`^I`), the end of each line (`$`), and `\r` (`^M`).
- `sed -n l` does the same.
- In `awk`, `print NF ": " $0` shows how it splits.

## Common pitfalls

- `uniq` without `sort`.
- `sort file > file`. Use `sort -o file file`.
- `awk "{print $1}"` in double quotes: the shell replaces `$1` first.
- `grep "$x"` when `x` starts with `-`, or has a dot. Use `grep -F -- "$x"`.
- Dates and numbers sorted as text: `10` comes before `9`.

## Further reading

- `info sed`, `info gawk`, `man jq`
- The GNU Awk User's Guide: gnu.org/software/gawk/manual
- [jqlang.org/manual](https://jqlang.org/manual)
