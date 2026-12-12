# 03 · Exercise: tidy up the branches

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)

## Goal

Somebody left a small website in a mess: a commit on no branch, a file that belongs to another branch, and names that are wrong. Fix it only with branches, without changing any existing commit.

## Setup

In a scratch folder:

```sh
/path/to/guides/git/03-branching/starter/setup.sh site
cd site
git status
git log --graph --oneline --all
```

Read both outputs before you touch anything. Draw the commits and the names on paper. To start again, delete `site` and repeat.

## Requirements

1. `HEAD` is detached, at the commit `Try a dark theme`. Keep the commit in a new branch, `dark-theme`.
2. Rename the branch `bolg` to `blog`.
3. `second.html` is not committed. It belongs on `blog`, in a commit called `Add the second post`.
4. Delete the branch `contact`, after making sure that its work is in `main`.
5. Create a branch `fix-title` at the first commit of the project, **without switching to it**.
6. Move the branch `experiment` to the commit where `main` is, also without switching.
7. Finish on `main`, with nothing pending.

## How to check it

```console
$ cd ..
$ /path/to/guides/git/03-branching/starter/check.sh site
ok    the branches
ok    main did not change
ok    dark-theme has the rescued commit
ok    blog has both posts
ok    second.html is in the second post's commit
ok    fix-title starts at the first commit
ok    experiment is at main
ok    you are on main
ok    nothing is pending
All correct.
```

[`solution/solve.sh`](solution/solve.sh) has the commands, with comments. Run it on a new copy from `setup.sh`.

## Questions

1. Why did `second.html` survive when you moved to `blog`? What if `blog` already had a different `second.html`? Try it.
2. Which command proves that `contact` is merged, **before** you delete it?
3. `dark-theme` and `blog` both changed things. Which files does `git diff dark-theme blog` show? And `git diff dark-theme...blog`? Explain the difference.
4. Start again, and switch to `main` without saving the detached commit. Read the warning, close the terminal, and recover the commit in a new one.

## Stretch goals

- Do the whole exercise without `git switch`, using only `git branch`, `git symbolic-ref` and `git commit`. Why is it harder?
- Show the current branch, and a mark if there are changes, in your shell's prompt.
- `git switch --orphan empty` creates a branch with no history. Commit something there, and look at the graph.
