# 08 · Finding bugs and lost work

## Goals

- Find the commit that introduced a bug with `bisect`, by hand and automatically.
- Ask who changed a line, when, and why, with `blame` and `log`.
- Recover commits and files that seem lost, with `reflog` and `fsck`.

## Bisect

It worked in version 1.0, it does not work now, and there are 60 commits in between. A binary search needs six tests, not 60: each one discards half of the commits.

```console
$ git bisect start
status: waiting for both good and bad commits
$ git bisect bad                      # the current one
status: waiting for good commit(s), bad commit known
$ git bisect good HEAD~59             # or a tag, such as v1.0
Bisecting: 29 revisions left to test after this (roughly 5 steps)
[9c4d09da63a9bc5757c23b3e0be98228d6438c74] Change 30
```

Git has put the files of the commit in the middle in your working tree (with a detached `HEAD`). Test, and answer `git bisect good` or `git bisect bad`. Repeat until it says which is the first bad one. At the end, or to give up:

```console
$ git bisect reset
Previous HEAD position was 6947551 Change 45
Switched to branch 'main'
```

If a commit cannot be tested, for example because it does not compile, `git bisect skip` tries another one nearby.

### With a script

If a command can decide, Git does everything. Its exit code is the answer:

| Exit code | Means |
|-----------|-------|
| 0 | good |
| 1–127, except 125 | bad |
| 125 | skip |
| 128 or more | stop the bisect |

```sh
#!/bin/sh
make || exit 125                  # cannot be tested
./app --sum 2 2 | grep -qx 4      # the last command gives the answer
```

```console
$ git bisect start HEAD HEAD~59          # the bad one, and then the good one
$ git bisect run ../test.sh
...
d7a69149f2ad971a5ec2a484697b5183944e4d6d is the first bad commit
commit d7a69149f2ad971a5ec2a484697b5183944e4d6d
Author: Ana <ana@example.com>
Date:   Sat Jan 3 02:00:00 2026 +0000

    Change 38
```

Keep the script **outside** the repository. Otherwise, it changes or disappears with every commit that Git visits.

The answer is only as good as the test. First run it by hand on a commit that you know is good, and on one that is bad.

Bisect also finds when something was *fixed*, or got slower. For those cases, `git bisect start --term-old=slow --term-new=fast` lets you use your own words.

It works better when each commit is small and can be built: one more reason to have a clean history (exercise 06).

## Who changed this line?

```console
$ git blame net.sh
^08b69b1 (Ana 2026-01-01 13:00:00 +0000 1) #!/bin/sh
022f4f77 (Ana 2026-01-04 00:00:00 +0000 2) # net price without VAT, in cents (build 60)
d7a69149 (Ana 2026-01-03 02:00:00 +0000 3) echo $(( $1 / 121 * 100 ))
```

For each line, the last commit that changed it. The `^` marks the first commit of the history. Then `git show d7a69149` tells the reason, if the message is good. In spite of its name, the command is for finding the context and not the guilty.

| | |
|---|---|
| `git blame -L 10,20 FILE` | only those lines |
| `git blame -w -C` | ignore changes in spaces, and follow code that was moved from other files |
| `git blame HASH^ -- FILE` | the situation before that commit: to continue further back |
| `--ignore-rev HASH` | skip a commit that only reformatted |

`git blame` only knows the lines that exist. To search through the changes:

| | |
|---|---|
| `git log -S'TEXT'` | commits that changed **how many times** the text appears: when it was added, or removed |
| `git log -G'REGEX'` | commits with a changed line that matches |
| `git log -L 3,3:net.sh` | the history of some lines; `-L :function:file.c` for a function |
| `git log --follow -- FILE` | also before the file was renamed |
| `git log --grep='VAT' -i` | in the messages |

```console
$ git log --oneline -S'/ 121 * 100' -- net.sh
d7a6914 Change 38
```

## The reflog

Each time that `HEAD` or a branch moves, Git writes where it was. So after a wrong `reset`, `rebase` or `commit --amend`, the old commits can be found:

```console
$ git reset --hard HEAD~3             # oh no
$ git reflog -3
342efdf HEAD@{0}: reset: moving to HEAD~3
022f4f7 HEAD@{1}: checkout: moving from d7a69149... to main
d7a6914 HEAD@{2}: checkout: moving from 649e19ec... to d7a69149...
$ git reset --hard HEAD@{1}
HEAD is now at 022f4f7 Change 60
```

`HEAD@{1}` is where `HEAD` was one movement ago. `git reflog show main` is the log of one branch, and `main@{yesterday}` also works.

A deleted branch loses its own reflog, but `HEAD`'s remembers the commits that you made:

```console
$ git branch -D tmp
Deleted branch tmp (was 2c297ce).
$ git reflog -2
022f4f7 HEAD@{0}: checkout: moving from tmp to main
2c297ce HEAD@{1}: commit: Lost work
$ git branch tmp 2c297ce
```

The reflog is **local**: it is not cloned or pushed. Its entries last 90 days, or 30 if the commit is not reachable from the branch any more.

## When not even the reflog knows

`git fsck` goes through all the objects, and lists those that nothing uses:

```console
$ git fsck --no-reflogs
dangling commit 2c297ce655c997968ddbb3c5102fcb5739ab27d2
dangling blob a50bcb6003fee24cd0dcb7d7da23c9150cd95457
```

- A dangling **commit** can be the tip of a deleted branch, or a dropped stash. Without `--no-reflogs`, Git does not mention those that the reflog remembers.
- A dangling **blob** is often a file that was added and never committed. Its contents are there, but not its name. `git cat-file -p` shows them, and `git fsck --lost-found` writes them all in `.git/lost-found/other/`.

What cannot be recovered with Git: changes that were **never added**. Your editor may have a local history.

| Lost | Look in |
|------|---------|
| commits after a `reset`, `rebase` or `--amend` | `git reflog` |
| a deleted branch | `git reflog` |
| a dropped stash | `git fsck --no-reflogs` |
| a file that was staged | `git fsck` |
| a file deleted in some commit | `git log --diff-filter=D -- FILE`, and `git restore --source=HASH^ FILE` |

## Debugging tips

- `git bisect log` prints the answers so far. Save them, remove a wrong one, and run `git bisect replay FILE`.
- `git bisect visualize --oneline` shows the remaining suspects.
- `git bisect start BAD GOOD -- src/` only considers the commits that touched a folder.
- `git log -g --format='%h %gd %cd %gs'` is a reflog with dates.

## Common pitfalls

- Answering "good" and "bad" the wrong way round, or testing with the program compiled from the previous commit. Build in each step.
- Forgetting `git bisect reset`, and working with a detached `HEAD`.
- A test that fails for another reason: a missing file, a busy port. Use 125 for those.
- Running `git gc --prune=now`, or recommending it, when something is missing. It deletes what you want to recover.

## Further reading

- *Pro Git*, chapters 7.10, "Debugging with Git", and 10.7, "Maintenance and Data Recovery"
- `git help bisect`, with many examples of scripts; `git help reflog`; `git help fsck`
