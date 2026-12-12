# 06 · Rewriting history

## Goals

- Correct the last commit, and any older one, before sharing them.
- Reorder, join, split and delete commits with an interactive rebase.
- Know the three modes of `git reset`.
- Undo a commit that is already published, with `git revert`.

## Two situations

| The commits are | To fix them |
|-----------------|-------------|
| only yours: not pushed, or in a branch that only you use | rewrite them: `amend`, `rebase -i`, `reset` |
| shared | add a new commit: `revert` |

Rewriting never modifies a commit. It creates others and moves the branch. The old ones stay in the repository for weeks, and the reflog knows where they are (exercise 08). So you can experiment without fear.

Why bother? The commits that you make while you work ("wip", "fix", "now it works") tell how you got there. The ones that you share should tell the reader what changed and why.

## The last commit

```console
$ git add forgot
$ git commit --amend --no-edit
[main 2617db5] Add the tests
 Date: Thu Jan 1 14:00:00 2026 +0000
 2 files changed, 2 insertions(+)
```

`--amend` replaces the last commit with one that also contains what is in the index. Without `--no-edit`, it opens the message too. The author's date is kept.

## Interactive rebase

`git rebase -i BASE` opens a list with the commits after `BASE`, the **oldest first**:

```
pick d506832 # Add the parser
pick 93b9a63 # Add the printer
pick 3f2e0d7 # Fix typo in parser
pick 33050d7 # WIP
pick 2617db5 # Add the tests
```

Edit the list, save it, and close the editor. Git executes it from top to bottom:

| Command | |
|---------|--|
| `pick` | apply the commit |
| `reword` | apply it, and edit its message |
| `squash` | join it with the **previous line**, and combine the messages |
| `fixup` | the same, but forget this commit's message |
| `edit` | apply it, and stop, so that you can change it |
| `drop`, or deleting the line | leave it out |
| `exec CMD` | run a command. The rebase stops if it fails |

Move the lines to change the order. To put the fix in the commit that it corrects:

```
pick d506832 # Add the parser
fixup 3f2e0d7 # Fix typo in parser
pick 93b9a63 # Add the printer
drop 33050d7 # WIP
pick 2617db5 # Add the tests
```

If it goes wrong, `git rebase --abort` while it is running, and `git reset --hard ORIG_HEAD` just after it has finished.

### Fixups, prepared in advance

While you work, you notice a mistake in an earlier commit. Record for which one the correction is:

```console
$ git commit --fixup ":/Add the parser"
[main e02e81e] fixup! Add the parser
$ git rebase -i --autosquash BASE
```

With `--autosquash`, the list opens with the lines already in their place. `git config --global rebase.autoSquash true` makes it the default for `-i`.

### Splitting a commit

Mark it with `edit`. When the rebase stops:

```sh
git reset HEAD~1               # undo the commit, and keep its changes in the files
git add -p                     # choose the first part
git commit -m "First part"
git add .
git commit -m "Second part"
git rebase --continue
```

### Testing each commit

`git rebase -x "make test" main` runs the tests after every commit, and stops at the first that fails. This finds commits that only work together with the next one, which make a bisect useless (exercise 08).

## `git reset`

`git reset COMMIT` moves the **current branch** to another commit. The mode says what else changes:

| Mode | Branch | Index | Working tree | Use |
|------|--------|-------|--------------|-----|
| `--soft` | moves | | | join the last commits into one: `reset --soft HEAD~3`, and commit |
| `--mixed` (default) | moves | reset | | undo commits, and choose again what to add |
| `--hard` | moves | reset | **overwritten** | throw everything away |
| `--keep` | moves | reset | updated, unless that would lose your changes | like `--hard`, but safe |

`--hard` destroys changes that you have not committed. Nothing can bring those back.

## Revert

```console
$ git revert --no-edit HEAD
[main c259427] Revert "WIP"
 1 file changed, 1 deletion(-)
 delete mode 100644 WIP
```

It creates a commit with the opposite changes. History only grows, so it is safe for shared branches. It can conflict, if later commits touched the same lines. Write in the message why you are reverting.

A merge needs `-m 1`, to say which parent is the main line. And after it, merging the same branch again brings **nothing**, since its commits are already in the history. Revert the revert first.

## Cherry-pick

`git cherry-pick COMMIT` copies one commit to the current branch. The typical use is taking a fix from `main` to a release branch. `-x` adds "(cherry picked from commit ...)" to the message. The result is another commit, and Git usually notices that they are equivalent when both branches meet.

## Removing a secret from the history

Deleting the file in a new commit is not enough, and neither is a revert: the old commit still has it.

1. **Revoke the password or the key.** If it was pushed, consider it stolen. This is the only step that really solves the problem.
2. Rewrite all the commits with [`git filter-repo`](https://github.com/newren/git-filter-repo), and agree with everybody who has a clone.

## Debugging tips

- Before a complicated rebase, `git branch backup`. It costs nothing, and `git diff backup` at the end shows whether the result is the same.
- `git range-diff published backup parser` compares the two versions of the series, commit by commit.
- `git status` during a rebase says which commands have been done, and which remain.
- "You asked to amend the most recent commit, but doing so would make it empty": you removed all its changes. Use `git reset HEAD~1`.

## Common pitfalls

- Reading the list from top to bottom as if it were `git log`. The order is the opposite.
- `squash` or `fixup` in the first line: there is no previous commit in the list.
- Committing normally, after an `edit`, what should have been an `--amend`.
- `git rebase -i` in a branch with merges: they disappear. `--rebase-merges` keeps them.
- Rewriting what you have already shared (exercise 04), and "fixing" the rejected push with `git pull`, which brings back all the old commits.

## Further reading

- *Pro Git*, chapters 7.6 and 7.7, "Reset Demystified"
- `git help rebase`, in particular "Interactive mode" and "Splitting commits"; `git help reset`, "Discussion"
