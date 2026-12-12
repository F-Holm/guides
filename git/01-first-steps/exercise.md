# 01 · Exercise: a recipe book

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)
- A text editor

## Goal

Create a repository with a precise history of seven commits, choosing what goes into each.

Work in a scratch folder outside this repository, such as `~/scratch`.

## Requirements

The commits, in order, with exactly these messages:

1. **`Add a README`**: create a repository called `recipes`, whose branch is `main`. Set your name and your email **only for this repository**. Commit a `README.md`.
2. **`Add the soup and bread recipes`**: one commit with two new files, `soup.txt` and `bread.txt`. The soup has at least these lines:

   ```
   Soup
   ----
   1 l of water
   2 onions
   5 spoons of salt

   Boil for an hour.
   ```

3. Now edit `soup.txt` **once**, with two changes: correct the salt to `1 spoon of salt`, and add a last line, `Add pepper at the end.` Commit them separately, without undoing anything by hand:
   - **`Fix the amount of salt in the soup`**
4. - **`Add pepper to the soup`**
5. **`Ignore the private notes`**: write a `notes.txt` that Git must not mention.
6. **`Rename bread.txt to focaccia.txt`**
7. **`Remove the README`**

At the end, `git status` has nothing to report, and `notes.txt` is still there.

## How to check it

From the folder that contains `recipes`:

```console
$ /path/to/guides/git/01-first-steps/starter/check.sh recipes
ok    the branch is main
ok    the identity is set in this repository
ok    the history
ok    the salt and the pepper are in separate commits
ok    both recipes are in one commit
ok    the rename is seen as a rename
ok    the final files
ok    notes.txt exists and is ignored
ok    nothing is pending
All correct.
```

[`solution/solve.sh`](solution/solve.sh) builds the same repository. Run it in an empty folder to compare.

## Questions

1. Edit `soup.txt`, run `git add soup.txt`, and edit it again. What does `git commit` record? Predict what `git diff`, `git diff --staged` and `git diff HEAD` show, and then look.
2. Did the rename store a second copy of the recipe? (Exercise 02 has the tools to find out.)
3. Add a line to `focaccia.txt`, and rename it in the same commit. Does `git show` still see a rename? And if you change all of it?
4. What is the difference between deleting a file with `rm` and with `git rm`?
5. Write a pattern in `.gitignore` that matches `soup.txt`. Does anything change? Why?

## Stretch goals

- Use `git add -p` with `e` to stage half of a line's change.
- Write a commit with a message body, in your editor. Compare `git log`, `git log --oneline` and `git log --format='%h %an: %s'`.
- Make `git diff` show changed words, not lines, for `soup.txt`.
