# 07 · Exercise: interruptions

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)

## Goal

Attend to two urgent requests without losing, or committing, the work in progress.

## Setup

```console
$ /path/to/guides/git/07-stash-and-worktrees/starter/setup.sh greeter
Created greeter.
$ cd greeter
$ git status --short --branch
## search
 M help.txt
M  search.txt
?? ideas.txt
$ git stash list
stash@{0}: On main: an old idea: more colors
```

You are working on `search`. One file is staged, another is changed, and a third is new.

## Requirements

1. **"There is a typo in the greeting!"** Using the stash, go to `main`, change `Helo` to `Hello` in `greeting.txt`, commit it as `Fix the greeting`, and return to `search`. The three files must be **exactly as they were**, including which one is staged.
2. **"Version 1 needs it too!"** Without a stash, and without changing anything in this folder, use another working tree. Create a branch `release-1` at the tag `v1`, with the same fix, and then remove the working tree.
3. The old stash does not apply any more: `main` has other colors. Turn it into a branch `old-idea`, which starts where the stash was made, with its changes in a commit called `Add more colors`. The stash ends up empty.

At the end, you are on `search`, with the work in progress untouched.

## How to check it

```console
$ cd ..
$ /path/to/guides/git/07-stash-and-worktrees/starter/check.sh greeter
ok    main has the fix
ok    main's fix changes only the greeting
ok    you are on search
ok    search has no new commits
ok    the work in progress is as it was
ok    release-1 is v1 and the fix
ok    release-1 has the right greeting
ok    only one working tree is left
ok    old-idea starts at v1
ok    old-idea has both colors
ok    the stash is empty
All correct.
```

[`solution/solve.sh`](solution/solve.sh) has the commands.

## Questions

1. In step 1, what would have happened to `ideas.txt` without `-u`? And to `search.txt` without `--index`?
2. Which command copied the fix to `release-1`? Are they the same commit?
3. In step 3, why does `git stash branch` fail in your own folder? What does it say?
4. Which of these does a second working tree share with the first: branches, the index, `HEAD`, the stash, untracked files, `user.name`?

## Stretch goals

- Solve step 1 without the stash: commit the work in progress, and undo the commit later with `git reset`. What is lost?
- Use `git stash push -p` to save only half of a file's changes.
- Drop a stash, and recover it.
