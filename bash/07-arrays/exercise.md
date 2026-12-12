# 07 · Exercise: words and cards

## Dependencies

- `bash` ≥ 5
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora), `brew install bash bats-core` (macOS)

## Goal

Count with an associative array, and shuffle an indexed one.

## Requirements

1. **`words.sh [-n N] [-x WORD]... [FILE...]`** prints the `N` most frequent words (10 by default):

   ```console
   $ echo "the cat, the dog. THE END; a cat" | ./words.sh -n 3 -x a
       3 the
       2 cat
       1 dog
   ```

   - a word is made of letters, digits and apostrophes. Upper and lower case are the same;
   - `-x` excludes a word, and can be repeated;
   - the most frequent come first, and those with the same count, in alphabetical order. The numbers take five columns;
   - it reads all the files, or stdin if there are none;
   - the text can contain `*`, `[`, `$(...)`. Nothing of it is executed or expanded;
   - with a wrong `N`, it explains how to use it, and the exit code is 2.

   You can use `cat` and `sort`, but not `awk`, `tr` or `uniq`.

2. **`deal.sh PLAYERS CARDS`** shuffles a Spanish pack (1 to 7, and 10 to 12, of `Coins`, `Cups`, `Swords` and `Clubs`), and deals `CARDS` cards to each player:

   ```console
   $ SEED=7 ./deal.sh 2 3
   Player 1: 1 of Cups, 3 of Coins, 4 of Coins
   Player 2: 2 of Cups, 3 of Cups, 5 of Clubs
   ```

   No card appears twice. With the same `SEED`, the result is the same (your cards do not need to be these). If there are not enough cards, or the arguments are wrong, the exit code is 2. Only Bash, without `shuf`.

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/07-arrays/solution/arrays.bats
arrays.bats
 ✓ words: counts, sorted by count and then by word
 ✓ words: -n and -x, also repeated
 ✓ words: several files, names with spaces, and stdin
 ✓ words: no globs, and no strange subscripts
 ✓ words: accents, if the locale is UTF-8
 ✓ words: wrong limits
 ✓ deal: everybody gets different cards
 ✓ deal: the same seed gives the same cards
 ✓ deal: one card, and wrong uses

9 tests, 0 failures
```

The references are [`solution/words.sh`](solution/words.sh) and [`solution/deal.sh`](solution/deal.sh).

## Questions

1. In `words.sh`, what would happen without `declare -A`? Try it, and look at the result with `declare -p`.
2. Why is `for word in $line` not a good way of splitting the line?
3. Compare the time of your script on a large file (`man bash > big.txt`) with this one. Why is the difference so big?

   ```sh
   tr -cs "[:alnum:]'" '\n' < big.txt | tr '[:upper:]' '[:lower:]' | sort | uniq -c | sort -rn | head
   ```

4. `RANDOM` goes from 0 to 32767. Is `RANDOM % 40` perfectly fair? Would you use it for a password?

## Stretch goals

- Let `words.sh -x @FILE` read the excluded words from a file.
- Write `undup.sh`, which prints the lines of a file without repetitions, **in their original order**, with an associative array.
