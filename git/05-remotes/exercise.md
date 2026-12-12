# 05 · Exercise: two people and a server

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)

## Goal

Simulate the daily work of two people who share a repository, on your own machine and without a network. You play both.

## Setup

```console
$ /path/to/guides/git/05-remotes/starter/setup.sh party
Created party: team.git (the server), ana and luis.
```

`team.git` is bare. `ana` and `luis` are clones of it, with their own identities. Use two terminals, one in each clone. Luis **must not** fetch until a step needs it.

## Requirements

1. **Ana** adds `guests.txt`, commits it as `Write the list of guests`, and pushes.
2. **Luis** adds `menu.txt`, and commits it as `Write the menu`. His push is rejected. He solves it without creating a merge commit, and pushes.
3. **Luis** creates the branch `music`, commits a `music.txt` as `Choose the music`, and pushes the branch, setting its upstream.
4. **Ana** gets the branch, adds a line to the file in a commit called `Add a waltz`, and pushes it.
5. **Luis** gets Ana's commit, merges `music` into `main` with a merge commit, pushes `main`, and deletes `music` on the server and in his clone.
6. **Ana** updates her `main`, and cleans up: neither `music` nor `origin/music` is left.
7. **Luis** creates an annotated tag, `v1`, and pushes it.
8. **Luis** creates another bare repository, `backup.git`, next to the first. He adds it to his clone as the remote `backup`, and pushes `main` and `v1` to it.

## How to check it

```console
$ /path/to/guides/git/05-remotes/starter/check.sh party
ok    the history in team.git
ok    the menu was rebased, not merged
ok    who wrote each commit
ok    music is deleted on the server
ok    ana is up to date
ok    ana's copy of origin has no music
ok    ana has nothing pending
ok    luis is up to date
ok    luis's copy of origin has no music
ok    luis has nothing pending
ok    v1 is an annotated tag in team.git
ok    luis has a remote called backup
ok    backup has main
ok    backup has v1
All correct.
```

[`solution/solve.sh`](solution/solve.sh) does the whole exercise, and prints each command with its result.

## Questions

1. After step 1, Luis runs `git status`. What does it say about `origin/main`? Is it true?
2. In step 2, why was the rebase acceptable? When would it not be?
3. In step 4, Ana never created a local `music` explicitly. What did `git switch` do? Look at her `.git/config`.
4. After step 5, and before step 6, does Ana still have the commits of `music`? Where?
5. What does Ana need in order to see the tag `v1`?

## Stretch goals

- Luis amends a commit on a branch that Ana has also pulled, and force-pushes it. What does Ana see when she pulls? How does she recover?
- Make `--force-with-lease` fail: Ana pushes to the branch just before Luis forces it.
- In `team.git`, run `git config receive.denyNonFastForwards true`, and try to force a push.
- Clone `team.git` with `--depth 1`, using a `file://` URL, and look at the history. Then run `git fetch --unshallow`.
