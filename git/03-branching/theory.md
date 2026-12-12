# 03 · Branching

## Goals

- Understand a branch as a movable name for a commit.
- Create, switch, rename, move and delete branches.
- Know what happens to uncommitted changes when you switch.
- Recognize a detached `HEAD`, and keep the commits made there.

## A branch is a pointer

A branch is a file with the hash of one commit (exercise 02). The "commits of the branch" are that one and all its ancestors. `HEAD` says which branch you are on, and a new commit moves that branch forward.

```console
$ git switch -c blog
Switched to a new branch 'blog'
$ cat .git/HEAD
ref: refs/heads/blog
$ git branch -v
* blog b0277d5 Add a style sheet
  main b0277d5 Add a style sheet
```

Two names for the same commit. After a commit on `blog`:

```console
$ git log --oneline --graph --all
* e7b21fa Add the blog
* b0277d5 Add a style sheet
* 6f53905 Add the home page
```

```
 6f53905 ◀── b0277d5 ◀── e7b21fa
                ▲            ▲
               main         blog ◀── HEAD
```

`main` did not move. Creating a branch is instant, whatever the size of the project, so use one for every piece of work.

## Commands

| | |
|---|---|
| `git branch` | list; `-v` with their commits, `-a` with the remote ones |
| `git switch blog` | move to a branch; `git switch -` returns to the previous one |
| `git switch -c blog` | create it and move there |
| `git switch -c fix v1.2` | create it at another commit |
| `git branch fix v1.2` | create it without moving |
| `git branch -m old new` | rename; `git branch -m new` renames the current one |
| `git branch -f name commit` | point an existing branch to another commit |
| `git branch -d name` | delete, if its commits are merged somewhere; `-D` always |
| `git branch --merged` | those whose commits are already in the current one |

Older texts use `git checkout`, which did the work of two newer commands: `git switch` for branches, and `git restore` for files.

Deleting a branch deletes the name, and not the commits. If no other name reaches them, they stay hidden until `git gc` removes them weeks later.

```console
$ git branch -d blog
error: the branch 'blog' is not fully merged
hint: If you are sure you want to delete it, run 'git branch -D blog'
```

## Switching with changes

`git switch` replaces the files of the working tree with those of the other branch. What about changes that you have not committed?

- If the two branches have the same version of the file, the change **stays** in the working tree. You take it with you:

  ```console
  $ git switch blog
  Switched to branch 'blog'
  M	index.html
  ```

- If they have different versions, Git refuses, and nothing is lost:

  ```console
  $ git switch main
  error: Your local changes to the following files would be overwritten by checkout:
  	blog.html
  Please commit your changes or stash them before you switch branches.
  Aborting
  ```

Untracked files follow the same rule. Carrying changes along is useful when you started to work on the wrong branch: `git switch -c right-branch`, and commit there.

## Detached HEAD

`HEAD` can also contain a commit, with no branch. This happens when you visit a tag or an old commit, and in the middle of a rebase or a bisect.

```console
$ git switch --detach main~1
HEAD is now at 6f53905 Add the home page
$ cat .git/HEAD
6f53905e94964c0093426dcef6e16f3763f24a36
```

It is a fine way to look around, and to try things. But a commit made here belongs to no branch, and when you leave, nothing points to it:

```console
$ git switch main
Warning: you are leaving 1 commit behind, not connected to
any of your branches:

  b1d821c Try something

If you want to keep it by creating a new branch, this may be a good time
to do so with:

 git branch <new-branch-name> b1d821c
```

To keep it, create a branch: `git switch -c NAME` before leaving, or the command above after. If you have lost the hash, `git reflog` has it (exercise 08).

## Comparing branches

| | |
|---|---|
| `git log main..blog` | commits in `blog` that are not in `main` |
| `git log --left-right main...blog` | commits in only one of them |
| `git diff main blog` | the differences between the two snapshots |
| `git diff main...blog` | what `blog` changed since it separated from `main` |
| `git merge-base main blog` | the commit where they separated |

Two dots and three dots mean different things for `log` and for `diff`. The useful pair is `log main..blog` and `diff main...blog`: the commits and the changes that a merge would bring.

## Debugging tips

- **"Which branch am I on?"** `git status`, or `git branch --show-current`, which prints nothing if `HEAD` is detached. Put it in your prompt: Git includes a `git-prompt.sh`.
- **"Which branches contain this commit?"** `git branch --contains b0277d5`.
- **"I committed on `main`, and it should have been a branch"**: `git branch feature` keeps the commit, and `git reset --keep HEAD~1` moves `main` back (exercise 06).
- **`git switch feature/login` fails to create the branch** when a branch called `feature` exists: refs are files, and a name cannot be both a file and a folder.

## Common pitfalls

- Starting a branch from wherever you are, instead of from an updated `main`. `git switch -c fix main` is explicit.
- `git checkout name`, when `name` is a file and not a branch: it discards the changes in that file. `git switch` and `git restore` avoid the confusion.
- Branches that live for months. The later they come together, the harder it is (exercises 04 and 13).

## Further reading

- *Pro Git*, chapter 3, "Git Branching"
- `git help switch`, `git help branch`, `git help gitrevisions`
