# 10 · Exercise: a new home

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)

## Goal

Write a global configuration with two identities and some aliases, and repair a project without `.gitattributes` or `.gitignore`.

## Setup

```sh
/path/to/guides/git/10-configuration-and-aliases/starter/setup.sh home
cd home
export HOME=$PWD GIT_CONFIG_NOSYSTEM=1 && unset XDG_CONFIG_HOME
```

The last line makes this folder your home **in this terminal**, so your real configuration is neither read nor changed. Close the terminal when you finish.

There are two repositories: `work/api`, which is empty, and `play/game`, which needs repairs.

## Requirements

1. In `~/.gitconfig`, and **not** in the repositories:
   - the name is `Ana`, and the email `ana@home.example`;
   - in every repository below `~/work/`, the email is `ana@work.example`;
   - new repositories start in `main`, `git pull` only accepts a fast-forward, and conflicts show the base.
2. Aliases:
   - `git last` shows the last commit, with the files that it changes;
   - `git unstage FILE` takes a file out of the index, without losing the changes;
   - `git cleanup` deletes the local branches that are merged in `main`, but never `main` or the current one. It works in any subfolder, and when there is nothing to delete.
3. In `play/game`, a `.gitattributes`: text files are stored with LF. `*.sh` is LF on every system, `*.bat` is CRLF on every system, and `*.png` is never converted. Apply it to the files that already exist, in the repository and on the disk.
4. A `.gitignore`:
   - the folder `build`, at the top. It was committed by mistake: take it out, **without deleting it** from the disk;
   - the files `*.log`, except `important.log`;
   - `.env`;
   - the contents of `uploads`, although the folder must exist in every clone.
5. At the end, `git status` has nothing to report.

## How to check it

In another terminal, or with the same `HOME`:

```console
$ /path/to/guides/git/10-configuration-and-aliases/starter/check.sh home
# configuration
ok    the identity in play/
ok    the identity in work/
ok    nothing is configured in the repositories
ok    new repositories use main
ok    pull only moves forward
ok    conflicts show the base
# the project
ok    the endings of notes.txt are LF in the repository
ok    run.sh is LF everywhere
ok    run.bat is LF in the repository, and CRLF in the files
ok    logo.png did not change
ok    ...and it is binary
ok    the files in the repository
ok    the others are still on the disk
ok    important.log is not ignored, but other.log is
ok    nothing is pending
# aliases
ok    git last
ok    git unstage FILE
ok    git cleanup deletes only the merged branches
All correct.
```

The checker runs `git cleanup`, so it deletes the branches `merged-1` and `merged-2`.

The solution is in [`solution/`](solution): the four files, and a [`solve.sh`](solution/solve.sh) that puts them in their place.

## Questions

1. Which email do you get in `work/api` if you move the `[includeIf]` to the top of the file? Why?
2. Before your changes, `git diff --stat` after `git add --renormalize .` lists some files. Which ones, and why not the others?
3. What happens to `build/game.bin` in a colleague's clone, when they pull your commit?
4. Why is `uploads/` in the `.gitignore` not enough, even with `!uploads/.gitkeep`?
5. Why does `logo.png` need a rule, if `text=auto` already recognizes binary files? Think of a small file without any zero byte.

## Stretch goals

- Add an alias `git recent` that lists the last ten branches that you used, with their dates.
- Write `git-standup`, a program in your `PATH` that lists your commits since yesterday in all the repositories of a folder.
- Set up [`delta`](https://github.com/dandavison/delta) as `core.pager`, or `git difftool` with your editor.
