# 14 · Capstone: recover and clean up a repository

## Goals

- Repair a repository that Git cannot even open, using what you know about its files.
- Clean a history in several branches at once, and remove a secret from it.
- Follow an order that does not make things worse.

This chapter has little new theory. It puts together the object model (02), rebase (06), the reflog and `fsck` (08), and remotes (05).

## Before touching anything

```sh
cp -R work work-before
```

Copy the **whole folder**, with its `.git`. A clone is not enough: it does not copy the reflogs, the unreachable objects or the index, and it may fail. Then look, and write down what you find, before you correct it.

Programs that repair automatically, `git gc` among them, can delete what you need. Leave them for the end.

## What is in `.git`, and how it is repaired

| | If it is damaged |
|---|---|
| `HEAD` | without it, `fatal: not a git repository`. It is one line: `ref: refs/heads/main` |
| `index` | it can always be rebuilt from `HEAD`: delete it, and run `git reset`. You only lose what was staged |
| `index.lock` | another Git is running, or died. Make sure of which, and delete it |
| `refs/heads/*` | 40 digits. The last line of `logs/refs/heads/NAME` has them: the first hash is where the branch was before, and the second, where it went |
| `packed-refs` | the refs that are not in their own files |
| `config` | text |
| `objects/` | see below |

### Objects

`git fsck --full` reads them all, and says which are missing or damaged. Since the name of an object is the hash of its contents, **any copy will do**, and it is impossible to put the wrong one in its place:

| The object | Where to look |
|------------|---------------|
| a recent blob | the file is still in the working tree: `git hash-object -w FILE` |
| anything that was shared | another clone: `git -C OTHER cat-file blob HASH \| git hash-object -w --stdin`, or a `git fetch` from it |
| a tree | the index, if it was not touched: `git write-tree` |
| a commit | its data may be in an email, a CI log or the reflog: `git hash-object -t commit -w` |

For other types than blobs, use `git cat-file TYPE HASH` and `git hash-object -t TYPE`. To find out which file a blob was: `git log --all --find-object=HASH`, or `git ls-tree -r HEAD | grep HASH`.

A damaged file has to be deleted first. If Git finds a file with that name, it believes that it already has the object, and writes nothing.

## Rewriting several branches

An interactive rebase changes one branch. If the error is in a commit shared by `main` and `maps`, rewriting `main` leaves `maps` hanging from the old commits. It is necessary to rewrite all the branches in the same operation:

```sh
git filter-repo --invert-paths --path deploy.env --mailmap mailmap.txt
```

[`git filter-repo`](https://github.com/newren/git-filter-repo) is the tool that Git's own documentation recommends. It is a Python program, which is installed separately. The older `git filter-branch` comes with Git. It is slow, and has traps in complex histories, but it is enough for a small one:

```sh
git filter-branch \
    --index-filter 'git rm --quiet --cached --ignore-unmatch deploy.env' \
    --env-filter   'export GIT_AUTHOR_EMAIL=ana@example.com GIT_COMMITTER_EMAIL=ana@example.com' \
    --msg-filter   'sed "s/^asdf$/feat: add Chile/"' \
    --prune-empty -- --branches
```

For each commit, it runs the filters and creates a new one. `--prune-empty` drops those that no longer change anything. `--branches` means all of them.

## Really deleting

After rewriting, the old commits are still there. Something still points to them: `refs/original/` (the copy that `filter-branch` leaves), the reflogs, `ORIG_HEAD`, the stash, and the tags. Remove those references, and then the objects:

```sh
git reflog expire --expire=now --all
git gc --prune=now
git cat-file --batch-all-objects --batch | grep -a -c SECRET      # 0?
```

This goes through every object, reachable or not. It is the only proof that counts.

And in the rest of the world it is still there: in other clones, in the server, in backups. If the secret was ever pushed, **change it**. Cleaning the history is tidiness, and not security.

## The order

1. Copy.
2. Repair, until `git fsck` is silent.
3. Rewrite everything that affects several branches, in one pass.
4. Details of each branch, with `rebase -i`.
5. Compare with the copy: `git diff OLD_HASH main` should show only what you wanted to change.
6. Delete the old objects, publish, and tell everybody to clone again.

## Debugging tips

- Read the first error and correct only that one. Each repair reveals the next problem.
- `GIT_TRACE_SETUP=1 git status` shows how Git looks for the repository.
- `xxd FILE | head` tells a damaged file from a healthy one: loose objects start with `7801`, or `789c`.
- `find .git -size 0` finds empty files, typical after a power cut.

## Further reading

- *Pro Git*, chapters 10.2, 10.3, 10.7 and 7.6
- `git help filter-branch`, "SAFETY"; `git help gitrepository-layout`; `git help fsck`
