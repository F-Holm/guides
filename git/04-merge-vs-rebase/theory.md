# 04 · Merge vs rebase

## Goals

- Join branches with a fast-forward, and with a merge commit.
- Understand and resolve conflicts.
- Use `rebase` to move commits, and know what it does to them.
- Choose between the two.

## Fast-forward

If `main` has not moved since the branch started, there is nothing to combine. Git only moves the pointer:

```console
$ git merge title
Updating b0277d5..22414b4
Fast-forward
 index.html | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
$ git log --oneline --graph
* 22414b4 Capitalize the title
* b0277d5 Add a style sheet
* 6f53905 Add the home page
```

## Three-way merge

If both branches have new commits, Git looks at **three** versions of each file: the two branches and their **merge base**, the commit where they separated.

| Base | Ours | Theirs | Result |
|------|------|--------|--------|
| A | A | B | B: only they changed it |
| A | B | A | B: only we changed it |
| A | B | B | B: the same change |
| A | B | C | **conflict** |

This is done for each part of the file, not for the whole file. The result is a commit with two parents:

```console
$ git merge title
Merge made by the 'ort' strategy.
 index.html | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
$ git log --oneline --graph
*   16df235 Merge branch 'title'
|\  
| * 22414b4 Capitalize the title
* | f90fd01 Style the footer
|/  
* b0277d5 Add a style sheet
* 6f53905 Add the home page
```

- `--ff-only` refuses to create a merge commit.
- `--no-ff` always creates one, even when a fast-forward is possible. The history then shows that those commits were one piece of work.
- `--squash` puts all the changes in the index as one, without recording a merge.

## Conflicts

```console
$ git merge title
Auto-merging index.html
CONFLICT (content): Merge conflict in index.html
Automatic merge failed; fix conflicts and then commit the result.
$ cat index.html
<<<<<<< HEAD
TITLE!
=======
Title
>>>>>>> title
intro
contact
```

The first part is ours, the branch that you are on. The second is theirs. The merge is paused, and you have all the time that you need:

1. `git status` lists the files with conflicts.
2. Edit each one until it is **what the project needs**, which is often neither side but a combination. Remove the markers.
3. Build and test. Changes can also contradict each other in places where there is no conflict: one side renames a function, and the other adds a call to it.
4. `git add` each file, which marks it as resolved.
5. `git merge --continue`, or `git commit`.

`git merge --abort` returns to the state before the merge.

It helps to see the base too. With `git config --global merge.conflictStyle zdiff3`:

```
<<<<<<< ours
TITLE!
||||||| base
title
=======
Title
>>>>>>> theirs
```

Now the intention of each side is clear: one made it louder, and the other capitalized it. To get the markers again in a file, in this style: `git checkout --conflict=zdiff3 index.html`.

| While it is paused | |
|---|---|
| `git diff` | only what is in conflict |
| `git log --merge -p` | the commits on both sides that touched those files |
| `git restore --ours FILE`, `--theirs` | take one side of a whole file |
| `git show :1:FILE`, `:2:`, `:3:` | the base, ours, and theirs, from the index |

## Rebase

`git rebase main` takes the commits of the current branch that are not in `main`, and applies them one by one on top of it:

```
 before                         after `git switch title; git rebase main`

 A ── B ── C   main             A ── B ── C   main
  \                                        \
   D ── E      title                        D' ── E'   title
```

`D'` and `E'` are **new commits**: they have the same message, author and changes as the old ones, but another parent, and so another hash. The history becomes a line, as if you had started your work today.

A conflict can appear in each commit. The steps are the same, but finish with `git rebase --continue`. There are also `--skip` and `--abort`.

```console
$ git rebase main
CONFLICT (content): Merge conflict in index.html
error: could not apply 22414b4... Capitalize the title
hint: Resolve all conflicts manually, mark them as resolved with
hint: "git add/rm <conflicted_files>", then run "git rebase --continue".
```

**Ours and theirs are swapped.** During a rebase, you are on `main`, adding your commits to it. So `HEAD` and "ours" are `main`, and "theirs" is your own commit.

`git rebase --onto main feature fix` moves the commits that are in `fix` but not in `feature` to `main`. Use it when a branch started from another branch.

## Which one?

| | Merge | Rebase |
|---|---|---|
| Existing commits | intact | replaced by new ones |
| The history says | what happened | a simplified version |
| Conflicts | once, all together | per commit |
| Safe if others have the commits | yes | **no** |

The important rule: **do not rebase commits that other people have based work on.** They would have the old ones, you would have the new ones, and the next merge would bring both.

A common practice:

- to update your own branch while you work: `git rebase main`;
- to put a finished branch in `main`: a merge, with or without `--no-ff`, as the team prefers (exercise 13).

## Debugging tips

- `git log --graph --oneline --all` before and after. If the result is not what you wanted, `git reset --hard ORIG_HEAD` returns to where the branch was before the last merge or rebase.
- `git merge-tree --write-tree main feature` tries a merge without touching anything, and reports the conflicts.
- **The same conflict again and again**: `git config --global rerere.enabled true` records your resolutions, and applies them the next time.
- `git range-diff main old-title title` compares the commits before and after a rebase.
- `git diff --check` finds markers that you forgot.

## Common pitfalls

- Resolving a conflict by taking "ours" without reading. It deletes a colleague's work, without any warning.
- Committing the markers.
- Making other changes in the merge commit. Nobody looks for them there.
- Being afraid. Until you push, everything can be undone.

## Further reading

- *Pro Git*, chapters 3.2, 3.6 and 7.8
- `git help merge`, in particular "How conflicts are presented"; `git help rebase`; `git help rerere`
