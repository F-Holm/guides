# 13 · Workflows

## Goals

- Know the common ways of organizing branches, and what each one is for.
- Choose between a merge commit, a squash and a rebase for finishing a branch.
- Write messages that a program can use, and version with them.
- Make an urgent correction in a version that is already published.

Git allows almost anything. A workflow is an agreement about which branches exist, how a change enters `main`, and how a version is made.

## Trunk-based development

There is one long-lived branch, `main`, which always works. Everybody integrates at least once a day:

```
main  ──●──●──●──●──●──●──●──▶
          \_/    \__/             branches of hours, or no branches
```

- Changes are small. What is not finished is hidden behind a *feature flag*, a condition in the configuration, and not in a branch.
- It needs good automatic tests, because `main` can go to production at any moment.

## Feature branches (GitHub flow)

`main` always works, and every change goes through a branch and a review:

1. `git switch -c feature/search` from an updated `main`;
2. commit, push, and open a pull request;
3. review, and automatic tests;
4. merge, deploy, and delete the branch.

This is the most common one. The branches should live for days. After weeks, the conflicts grow, and nobody wants to review 2000 lines.

## Release branches

If several versions are in use at the same time, as in an installed program or a library, each one needs a branch for its corrections:

```
main         ──●────●────●────●──▶
               │ v1.2.0  fix
release/1.2    └────●'──▶
                    v1.2.1
```

Fix in `main` first, and copy the commit to the release branch with `git cherry-pick -x` (exercise 06). In the other direction, someday somebody forgets to bring the correction to `main`, and the bug returns in the next version.

**Git flow** is an older and more complicated model, with `develop`, `release/*` and `hotfix/*` as well as `main`. Its own author recommends something simpler for software that is deployed continuously.

## Finishing a branch

| | Result in `main` | Good when |
|---|---|---|
| `merge --no-ff` | all the commits, and a merge | the steps are valuable, and the branch matters as a unit |
| `merge --squash` | one commit | the commits are noise: "wip", "fix tests" |
| `rebase`, and `--ff-only` | all the commits, in a line | each commit is good on its own |

These are the three buttons of a pull request on GitHub. Choose one for the project: a history that mixes them is hard to read.

After a squash, Git does not know that the branch was merged, because the new commit has no relation with the old ones. Delete the branch (with `-D`), and **do not continue working on it**: the next merge would bring the same changes again, as conflicts.

## Conventional Commits

```
feat(search): ignore the case

BREAKING CHANGE: `search()` returns an iterator, and not a list.
```

`type(scope): description`, and optionally a body and footers. The types that matter for the users are `feat` and `fix`. The others are `docs`, `refactor`, `perf`, `test`, `build`, `ci`, `chore`, `style`. A change that breaks compatibility has a `!` before the colon, or a footer `BREAKING CHANGE:`.

The advantage is that programs can read the history. A hook checks the format (exercise 09), and from the messages come the version and the changelog.

## Semantic versions

`MAJOR.MINOR.PATCH`, for example `2.4.1`:

| Change | Commits | 2.4.1 becomes |
|--------|---------|---------------|
| incompatible | any with `!` or `BREAKING CHANGE` | 3.0.0 |
| new, and compatible | `feat` | 2.5.0 |
| corrections | `fix`, `perf` | 2.4.2 |

The largest one wins, and the numbers to its right return to zero. Before `1.0.0`, anything can change.

```console
$ git describe --tags
v1.2.0-4-g5940c9e
```

`git describe` gives a name to any commit: the last tag that it can reach, four commits later, at `5940c9e`. It is useful as the version of an intermediate build. With `--abbrev=0`, it prints only the tag. Tags for versions are annotated, and never move: if 1.2.1 is wrong, publish 1.2.2.

Tools such as semantic-release, release-please or git-cliff do all of this. The [GitHub guide](../../github/README.md) automates a release with Actions.

## Writing good commits

- One idea for each commit, with its tests.
- The message explains **why**. Mention the issue: `Closes #123`.
- Each commit builds, and passes the tests.
- Formatting goes in separate commits. List them in `.git-blame-ignore-revs`, so that `git blame` skips them.

## Debugging tips

- `git log --first-parent main` reads the history as a list of finished branches.
- `git branch --merged main` does not list branches that were squashed. `git cherry main feature` marks with `-` the commits whose changes are already in `main`, if they were copied one by one.
- `git tag --contains HASH` says which versions have a correction.
- `git log v1.2.0..v1.3.0 --oneline` is what changed between two versions.

## Common pitfalls

- Adopting a complex model for a team of three.
- Sorting versions as text: `v1.10.0` would come before `v1.9.0`. Use `git tag --sort=version:refname`.
- Corrections made only in the release branch.
- Moving a tag that others have already downloaded. Their Git will not update it.

## Further reading

- *Pro Git*, chapters 3.4 and 5
- [trunkbaseddevelopment.com](https://trunkbaseddevelopment.com), [conventionalcommits.org](https://www.conventionalcommits.org), [semver.org](https://semver.org)
- `git help gitworkflows`: how the Git project itself works
