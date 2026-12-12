# 01 · First steps

## Goals

- Create a repository, and record changes in it.
- Understand the three places where a file can be: the working tree, the index and the history.
- Choose exactly what goes into each commit.
- Read `status`, `diff`, `log` and `show`.

## What Git stores

A **commit** is a snapshot of the whole project, with an author, a date, a message, and a link to the previous commit. The chain of commits is the **history**. All of it is in the `.git` folder, on your machine: nothing in this exercise uses the network.

Git is not GitHub. GitHub is a service that hosts repositories, and adds issues, reviews and automation around them.

## Who you are

Every commit has an author. Set it once for all your repositories, or for a single one:

```sh
git config --global user.name "Ana"
git config --global user.email "ana@example.com"
git config user.email "ana@work.example"        # only in this repository
```

## The three places

```
 working tree  ── git add ──▶  index  ── git commit ──▶  history
 (your files)                  (the next commit)         (.git)
```

The **index**, also called the staging area, holds the contents of the next commit. You prepare it, look at it, and then commit it.

```console
$ git init -b main recipes && cd recipes
$ printf 'water\nonions\nsalt\n' > soup.txt; echo '# Recipes' > README.md
$ git status
On branch main

No commits yet

Untracked files:
  (use "git add <file>..." to include in what will be committed)
	README.md
	soup.txt

nothing added to commit but untracked files present (use "git add" to track)
```

`git add` copies the file's contents **as they are now** into the index. Later changes need another `git add`:

```console
$ git add soup.txt
$ echo pepper >> soup.txt
$ git status -s
AM soup.txt
?? README.md
```

The short status has two columns: the index, and the working tree. `A` means that `soup.txt` is new in the index, and `M` that it has changed again since. `??` is untracked.

## Seeing the differences

| Command | Compares |
|---------|----------|
| `git diff` | the working tree with the index: what you have not added |
| `git diff --staged` | the index with the last commit: what you are about to commit |
| `git diff HEAD` | the working tree with the last commit: both |

```console
$ git diff
diff --git a/soup.txt b/soup.txt
index 4440d80..d0e6fb8 100644
--- a/soup.txt
+++ b/soup.txt
@@ -1,3 +1,4 @@
 water
 onions
 salt
+pepper
```

`@@ -1,3 +1,4 @@` says where: 3 lines from line 1 before, 4 lines from line 1 after. Lines that start with `-` were removed, and with `+`, added.

`git diff --word-diff` shows changes inside the lines, which is better for prose.

## Committing

```console
$ git add soup.txt
$ git commit -m "Add the soup"
[main (root-commit) d276296] Add the soup
 1 file changed, 4 insertions(+)
 create mode 100644 soup.txt
```

`d276296` is the start of the commit's identifier. Without `-m`, Git opens your editor, and you can write a longer message:

```
Fix the amount of salt in the soup

Five spoons made it impossible to eat. The original recipe was
for ten people.
```

Good messages have a first line of up to about 50 characters, in the imperative ("Fix", not "Fixed"), a blank line, and then **why** the change was needed. The diff already says what changed.

Good commits contain **one** change. They are easier to review, to undo, and to search (exercise 08).

### Part of a file

`git add -p` (`--patch`) shows each part of the changes, called a **hunk**, and asks whether to stage it:

| Key | |
|-----|--|
| `y`, `n` | stage this hunk, or not |
| `s` | split it into smaller ones |
| `e` | edit it by hand |
| `q` | stop |
| `?` | help |

With it, two unrelated fixes in one file become two commits. Check the result with `git diff --staged` before committing.

### Shortcuts

`git commit -a` adds every change in files that Git already follows. It does not add new files, and it does not let you choose. `git add .` adds everything below the current folder, including what you did not mean to: look at `git status` first.

## Reading the history

```console
$ git log
commit 541fe82856a9afc701f8cf8b00808bf5dff880cb
Author: Ana <ana@example.com>
Date:   Thu Jan 1 11:00:00 2026 +0000

    Add a README

commit d2762962181d7c437544acc9d69295aa1b2e5291
Author: Ana <ana@example.com>
Date:   Thu Jan 1 10:00:00 2026 +0000

    Add the soup
$ git log --oneline
541fe82 Add a README
d276296 Add the soup
```

| Command | Shows |
|---------|-------|
| `git show` | the last commit, with its changes; `git show d276296` for another |
| `git log -p` | the changes of every commit; `--stat` only counts them |
| `git log -3` | the last three |
| `git log -- soup.txt` | the commits that changed a file |
| `git show d276296:soup.txt` | a file as it was in that commit |

## Undoing, before the commit

| You want to | Command |
|-------------|---------|
| take a file out of the index, and keep your changes | `git restore --staged soup.txt` |
| **lose** the changes in the working tree | `git restore soup.txt` |
| bring back a file from an older commit | `git restore --source=d276296 soup.txt` |

`git restore soup.txt` cannot be undone, because Git never had those changes. Anything that you have committed, in contrast, is very hard to lose (exercise 08).

## Renaming, deleting, ignoring

```sh
git mv bread.txt focaccia.txt
git rm README.md                # deletes it in the working tree and the index
git rm --cached notes.txt       # only in the index: stop following it, but keep the file
```

Git does not record renames. It notices, when showing the history, that a file disappeared and another with similar contents appeared.

A `.gitignore` file lists patterns of files that Git should not mention: build results, dependencies, secrets, your editor's files.

```
notes.txt
build/
*.log
!important.log
```

It has no effect on files that are already followed. Commit the `.gitignore` itself, so that everyone shares it.

## Debugging tips

- **"Why is this file ignored?"** `git check-ignore -v notes.txt` shows the file and the line of the pattern.
- **"Why is my change not in the commit?"** You edited the file after `git add`, or never added it. `git status` says which.
- **"Author identity unknown"**: set `user.name` and `user.email`.
- **The screen is stuck with a `:` at the bottom**: it is the pager, `less`. Press `q`. `git --no-pager log` does not use it.
- **An unknown editor opened**: in vim, `:q!` leaves without saving, and the commit is cancelled. Choose another with `git config --global core.editor nano`.

## Common pitfalls

- Committing secrets. Deleting the file in a later commit does not remove it from the history: change the password.
- Committing generated files. They change all the time, and cause conflicts.
- `git init` in the wrong folder, such as your home. `git rev-parse --show-toplevel` says where the repository starts. Delete the `.git` folder that is too many.
- One commit at the end of the day called "changes".

## Further reading

- *Pro Git*, chapters 1 and 2: git-scm.com/book
- `git help tutorial`, `git help everyday`
- `git help <command>`, such as `git help add`; `git add -h` is a summary
