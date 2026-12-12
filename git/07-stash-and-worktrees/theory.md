# 07 · Stash and worktrees

## Goals

- Put unfinished work away, and bring it back.
- Work on two branches at the same time, in two folders.
- Know which of the two to use.

You are in the middle of something, with files half changed, and an urgent problem appears in another branch. There are three ways out: a temporary commit, a stash, or a second working tree.

## Stash

`git stash` saves the changes of the index and the working tree, and leaves everything as in the last commit:

```console
$ git status -s
 M app.txt
?? new.txt
$ git stash push -u -m "colors, half done"
Saved working directory and index state On main: colors, half done
$ git stash list
stash@{0}: On main: colors, half done
$ git stash pop
...
Dropped refs/stash@{0} (742c1a33d8cdbd470df11f6f00d8a1bd378274b6)
```

| | |
|---|---|
| `git stash push -m TEXT` | save, with a description. Plain `git stash` does it without one |
| `-u` | also the untracked files. **Without it, they stay where they are** |
| `-p`, or `-- FILE` | only some changes, or some files |
| `--staged` | only what is in the index |
| `--keep-index` | save everything, but leave what is staged also in the files: to test exactly what you will commit |
| `git stash list` | all of them. `stash@{0}` is the newest |
| `git stash show -p stash@{1}` | its changes; `--include-untracked` for the new files |
| `git stash apply`, `pop` | bring it back; `pop` also deletes it from the list |
| `--index` | restore as well what was staged. By default, everything comes back unstaged |
| `git stash drop` | delete one |

The stash does not belong to a branch. You can save in one and apply in another, which is how to move changes when `git switch` refuses (exercise 03).

### What it is

A stash is a commit with two or three parents: where you were, the index, and the untracked files. `refs/stash` points to the newest one, and the older ones are its reflog.

```console
$ git log --oneline --graph stash@{0}
*-.   742c1a3 On main: colors, half done
|\ \  
| | * 25025bc untracked files on main: f80d9eb Start
| * 2ce12ff index on main: f80d9eb Start
|/  
* f80d9eb Start
```

### Conflicts

If the files have changed since, `pop` can conflict. Then it does **not** delete the stash:

```console
$ git stash pop
Auto-merging app.txt
CONFLICT (content): Merge conflict in app.txt
...
The stash entry is kept in case you need it again.
```

Resolve, and then `git stash drop`. Or give up with `git reset --merge`, and use `git stash branch NAME`: it creates a branch at the commit where the stash was made, where it applies without conflicts, and leaves you there. From then on it is a normal merge.

## Worktrees

One repository can have several working trees, each in its folder and with its own branch:

```console
$ git worktree add ../app-fix fix
Preparing worktree (checking out 'fix')
HEAD is now at f80d9eb Start
$ git worktree list
/home/ana/app     02dbf7e [main]
/home/ana/app-fix f80d9eb [fix]
```

In `../app-fix` everything works as usual, and your first folder has not been touched: the editor, the build and the running tests go on. Commits, branches, the stash and the configuration are shared, because there is only one `.git`. The index and `HEAD` belong to each working tree. In the new folder, `.git` is a small file:

```console
$ cat ../app-fix/.git
gitdir: /home/ana/app/.git/worktrees/app-fix
```

| | |
|---|---|
| `git worktree add -b NEW FOLDER START` | with a new branch |
| `git worktree add --detach FOLDER COMMIT` | to look at a version, or build it |
| `git worktree remove FOLDER` | delete it. It refuses if something would be lost |
| `git worktree prune` | forget those whose folder you deleted by hand |

A branch can only be in one working tree at a time:

```console
$ git switch fix
fatal: 'fix' is already used by worktree at '/home/ana/app-fix'
```

## Which one?

| Situation | |
|-----------|--|
| Two minutes in another branch | stash |
| Pulling with changes in the files | stash, or `git pull --rebase --autostash` |
| Hours or days in two branches | worktree |
| Comparing the behaviour of two versions | worktree |
| A slow build that depends on the branch | worktree |
| Leaving work until tomorrow | a commit on your branch. Amend it later |

Work that waits in the stash is easy to forget: it is in no branch, and it is not pushed. If it should survive the week, commit it.

## Debugging tips

- **"I dropped a stash by mistake"**: the message of `drop` has its hash, and `git stash apply HASH` works. Without the hash, look for it with `git fsck --no-reflogs | grep commit` (exercise 08).
- **"My new file is not in the stash"**: you forgot `-u`, and the file is still in the folder. A file that is *ignored* needs `-a`.
- **"Your local changes would be overwritten"** on `pop`: commit or stash the current ones first.

## Common pitfalls

- `git stash clear` deletes all of them, without asking.
- A worktree inside the repository's own folder appears as an untracked folder. Put it next to it.
- Dependencies and build results are not shared: a new worktree needs its own `npm install` or first build.
- Deleting a worktree's folder with `rm`, and wondering why its branch is "already used". Run `git worktree prune`.

## Further reading

- *Pro Git*, chapter 7.3, "Stashing and Cleaning"
- `git help stash`, with examples at the end; `git help worktree`
