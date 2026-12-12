# 14 · Capstone: the atlas after the power cut

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)
- Optional: [`git-filter-repo`](https://github.com/newren/git-filter-repo) (`sudo apt install git-filter-repo`, `brew install git-filter-repo`)

## Goal

The power went off while Ana was committing, and her repository does not open. She had not pushed for a week. Recover everything, make the history presentable, and publish the first version.

## Setup

```console
$ /path/to/guides/git/14-capstone/starter/setup.sh atlas
Created atlas: work (broken), backup (a clone from last week) and server.git (empty).
$ cd atlas/work
$ git status
fatal: not a git repository (or any of the parent directories): .git
```

`backup` is healthy, but it does not have last week's commits. Do not change it. `server.git` is the bare repository where the result goes.

## Requirements

1. **Repair** `work`. `git fsck --full` reports no errors, the branches `main` and `maps` are where they were before the power cut, and no file is lost. Do not copy `backup` over `work`.

2. **Clean up** the history. In both branches:
   - the file `deploy.env`, with a secret token, never existed;
   - the author and the committer are always `ana@example.com`. The new laptop had another address;
   - the commit `asdf` is called `feat: add Chile`.

   In `main`, the commit `wip` is part of the next one. The result:

   | `main` | `maps`, which starts at `docs: explain the format` |
   |--------|--------|
   | `feat: start the atlas` | `feat: add the maps` |
   | `feat: add the cities` | `feat: add the map of Chile` |
   | `feat: add Chile` | |
   | `docs: explain the format` | |
   | `feat: add the rivers` | |
   | `fix: correct the population of Chile` | |

3. **Delete the secret**. No object in `work` contains it, not even the unreachable ones.

4. **Publish**: add `../server.git` as `origin`, and push both branches and an annotated tag `v1.0.0` on `main`.

## Hints

<details>
<summary>How many things are broken?</summary>

Six: `HEAD`, the index, a lock, a branch, and two objects.

</details>

<details>
<summary>The commits of the branch <code>maps</code></summary>

Its file has zeros, but `.git/logs/refs/heads/maps` is intact.

</details>

<details>
<summary>An object that is in neither repository</summary>

Which file was it? Perhaps you have the file, if not the object.

</details>

<details>
<summary>The secret is still there after the rewrite</summary>

List everything that can point to the old commits: `refs/original`, the reflogs, `ORIG_HEAD`. Only then does `git gc --prune=now` delete them.

</details>

## How to check it

```console
$ cd ../..
$ /path/to/guides/git/14-capstone/starter/check.sh atlas
# the repair
ok    git fsck finds nothing wrong
ok    you are on main
ok    the branches
ok    nothing is pending
# the history
ok    main
ok    maps
ok    maps starts at the same commit as before
ok    everybody has the right address
ok    the files
ok    the rivers
ok    the first version of the countries
# the secret
ok    no object contains the token
ok    nor on the server
# the release
ok    main is on the server
ok    maps is on the server
ok    v1.0.0 is an annotated tag there
ok    ...at main
All correct.
```

[`solution/solve.sh`](solution/solve.sh) does everything, with comments.

## Questions

1. Write down the first error message of each damage, and what Git was trying to read. Would you recognize it next time?
2. Why can nobody trick you by giving you a false version of a missing object?
3. Which of the damages would have had no solution if the working tree had been lost too?
4. `backup` still contains the token. What would happen if its owner ran `git pull`, and then `git push`? What should they do?
5. Rewriting changed the hash of `feat: start the atlas`, the first commit, or not? Why?

## Stretch goals

- Do part 2 with `git filter-repo`.
- Write `doctor.sh`, which diagnoses a repository: `HEAD`, locks, refs, index and objects, and suggests a repair for each problem.
- Damage the repository in other ways, and solve them: a tree instead of a blob, a truncated pack, or an empty `config`.

## Where to go next

- The [GitHub guide](../../github/README.md): issues, pull requests, reviews, Actions and releases from the terminal.
- *Pro Git*, chapter 10, and then the source code of Git: the first commit, by Linus Torvalds, has 1244 lines, and the same object model.
