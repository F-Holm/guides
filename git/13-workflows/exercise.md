# 13 · Exercise: two releases in one afternoon

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)
- A language for the two programs. The solution uses `bash` and `sed`.

## Goal

Finish two branches, publish an urgent correction of the version in production, and automate the number and the changelog of the next one.

## Setup

```console
$ /path/to/guides/git/13-workflows/starter/setup.sh shop
Created shop.
$ cd shop
$ git log --graph --oneline --all
* 56d0d63 fix tests
* f33c912 it works
* fb6e146 wip
| * 1fbdfe4 fix(price): round to the nearest cent
|/  
| * 6853086 fix(search): ignore the case
|/  
* eee91ec feat(search): search by name
* 8c02f3c docs: write the manual
* 4561444 feat(payment): accept cards
* d13415f feat: add the cart
```

The project uses Conventional Commits, and no merge commits in `main`. Production has `v1.2.0`.

## Requirements

In this order:

1. `feature/coupons` works, but its commits are worthless. It becomes **one** commit in `main`, `feat(cart): add coupons`. Delete the branch.
2. `fix/rounding` has one good commit. Bring it to `main` as it is, without a merge commit. Delete the branch.
3. The rounding error is urgent in production, but the search and the coupons cannot go out yet. Create `release/1.2` and publish `v1.2.1`, with **only** that correction. The commit says where it was copied from. The tag is annotated.
4. Write `next-version.sh`, which prints the next version from the commits since the last tag that `HEAD` can reach:
   - `!` or a `BREAKING CHANGE:` footer: major; `feat`: minor; `fix` or `perf`: patch;
   - only commits of other types: nothing on stdout, and the exit code 1;
   - no version yet: `v0.1.0`.
5. Write `changelog.sh RANGE`, which prints Markdown with the sections `## Breaking changes`, `## Features` and `## Fixes` (which includes `perf`), in this order and without the empty ones. The items go from oldest to newest, as in the example. A breaking change only appears in the first section, and it is enough to recognize the `!`.
6. Commit both programs in `main` as `build: compute the version and the changelog`. Then create the annotated tag of the next version, with the changelog in its message.

## How to check it

```console
$ ./changelog.sh v1.2.0..v1.3.0
## Features

- **search:** search by name (eee91ec)
- **cart:** add coupons (5940c9e)

## Fixes

- **search:** ignore the case (6853086)
- **price:** round to the nearest cent (e71b4bd)
$ cd ..
$ /path/to/guides/git/13-workflows/starter/check.sh shop
# the branches
ok    the branches
ok    the history of main
ok    main has no merge commits
ok    release/1.2 is 1.2.0 and the fix
ok    ...which says where it comes from
ok    v1.2.1 is release/1.2
ok    v1.3.0 is main
# next-version.sh
ok    only fixes
ok    a feature
ok    a breaking change, with !
ok    a breaking change, in the footer
ok    nothing to release
ok    no version yet
# changelog.sh
ok    the changelog
All correct.
```

The checker also runs your programs in other repositories.

The solutions are [`next-version.sh`](solution/next-version.sh), [`changelog.sh`](solution/changelog.sh), and the commands in [`solve.sh`](solution/solve.sh).

## Questions

1. Why does `git branch -d` refuse to delete `feature/coupons` after the squash?
2. On `main`, after step 3, what does `git describe --tags` say: `v1.2.0-…` or `v1.2.1-…`? Why? Is that a problem for `next-version.sh`?
3. The rounding commit is now in two branches. What happens if you merge `release/1.2` into `main`?
4. In step 6, the headings of the changelog can disappear from the message of the tag. Why, and which option avoids it?
5. Which of the three workflows would you choose for a website, for a mobile application, and for a library that other companies use?

## Stretch goals

- Let `next-version.sh --pre rc` print `v1.3.0-rc.1`, `rc.2`...
- Connect the hook `commit-msg` of exercise 09 to this repository.
- Generate the whole `CHANGELOG.md`, with a section for each tag.
