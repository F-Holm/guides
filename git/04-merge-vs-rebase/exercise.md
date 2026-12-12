# 04 · Exercise: four branches, four merges

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)

## Goal

Bring four branches into `main`, each in a different way, and resolve two conflicts.

## Setup

```console
$ /path/to/guides/git/04-merge-vs-rebase/starter/setup.sh cafe
Created cafe.
$ cd cafe
$ git log --graph --oneline --all
* 9b44949 Show the currency
| * 514b778 Add the summer hours
| * 5ab734a Add juice to the menu
|/  
| * 92c7f41 Fix a typo
| * d8b547a Raise the price of the coffee
|/  
* 60af51f Open the cafe
```

Before each step, predict whether there will be a conflict, and what the graph will look like.

## Requirements

In this order, starting on `main`:

1. **`typo`**: merge it with a fast-forward. Make Git fail if that is not possible.
2. **`currency`**: merge it. `main` raised the price of the coffee, and `currency` added `EUR` to every line. The result needs **both**. Keep the message that Git proposes.
3. **`summer`**: rebase it onto `main`, keeping its two commits, and then bring it to `main` with a fast-forward. Its line for the juice must be kept too.
4. **`contact`**: create it from `main`, add a file `contact.txt` in one commit, and merge it **with a merge commit**, although a fast-forward is possible. Keep the proposed message.

The final `menu.txt`:

```
Coffee 2.20 EUR
Tea 1.50 EUR
Cake 3.00 EUR
Juice 2.80 EUR
```

## How to check it

```console
$ git log --graph --oneline
*   40747cf Merge branch 'contact'
|\  
| * fcbb3e0 Add the contact address
|/  
* 4de3be7 Add the summer hours
* 91eaa50 Add juice to the menu
*   d792c64 Merge branch 'currency'
|\  
| * 9b44949 Show the currency
* | 92c7f41 Fix a typo
* | d8b547a Raise the price of the coffee
|/  
* 60af51f Open the cafe
$ cd ..
$ /path/to/guides/git/04-merge-vs-rebase/starter/check.sh cafe
ok    the first-parent history of main
ok    there are exactly two merge commits
ok    contact was merged with a merge commit
ok    ...although a fast-forward was possible
ok    the menu has all the changes
ok    no conflict markers are left
ok    everything is merged
ok    you are on main
ok    nothing is pending
All correct.
```

Your hashes are different: they depend on the date. [`solution/solve.sh`](solution/solve.sh) has the commands.

## Questions

1. In step 2, only the price of the coffee changed on both sides. Why does the conflict include the three lines?
2. In step 3, `summer` only **added** a line, and nobody else touched it. Why is there a conflict?
3. During the rebase, which version does `<<<<<<< HEAD` show: yours, or `main`'s?
4. Compare `git log` and `git log --first-parent`. When is the second one useful? What would it show if you had merged `contact` with a fast-forward?
5. Start again, and do step 3 with `merge` instead of `rebase`. How many conflicts do you resolve? Which graph do you prefer?

## Stretch goals

- Turn on `rerere`, abort the merge of step 2 after resolving it, and repeat it. What does Git do?
- Undo everything with a single command, returning `main` to its first position. (`git reflog show main`.)
- Merge two branches at once, with `git merge a b`. When does it work?
