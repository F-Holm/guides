# Git

> **Status: in progress.** Exercises with a link are complete; the others are coming.

A guide to Git, from the first commit to its internals: the object model, branching, merging and rebasing, remotes, rewriting history, finding bugs with bisect, hooks, submodules, signed commits, and team workflows.

## Dependencies

| Tool | Used for |
|------|----------|
| `git` ≥ 2.40 | everything |
| `gnupg` and/or `openssh` | signing commits and tags |
| `git subtree` | exercise 11. It comes with git on Debian, Ubuntu and macOS (Homebrew), and in the package `git-subtree` on Fedora |
| `git-lfs` (optional) | large files |
| a text editor set as `core.editor` | commit messages, interactive rebase |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `git/git.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is Ubuntu 26.04 with git (and its manual: `git help rebase`), GnuPG, OpenSSH, Git LFS, shellcheck, nano and vim. VS Code copies your `~/.gitconfig` into the container and forwards your SSH agent, so your identity and SSH keys work inside it.
- Practice repositories created in the exercises belong in a scratch folder (for example `~/scratch` inside the container), not inside this repository.

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install git gnupg openssh-client git-lfs
```

**Fedora**

```sh
sudo dnf install git git-subtree gnupg2 openssh-clients git-lfs
```

**macOS** (Homebrew)

```sh
brew install git gnupg git-lfs
```

**First-time configuration**

```sh
git config --global user.name "Your Name"
git config --global user.email "you@example.com"
git config --global init.defaultBranch main
```

### Check your setup

```sh
git --version
git config --global --list
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | [First steps](01-first-steps/theory.md) | `init`, `add`, `commit`, `status`, `diff`, `log`, the staging area, `add -p`, `.gitignore` |
| 02 | [The object model](02-the-object-model/theory.md) | blobs, trees, commits, tags and refs; `cat-file`, `hash-object`, `mktree`, `commit-tree`; reading an object without Git |
| 03 | [Branching](03-branching/theory.md) | branches as pointers, `switch`, carrying changes along, `HEAD`, detached `HEAD` |
| 04 | [Merge vs rebase](04-merge-vs-rebase/theory.md) | fast-forward, three-way merges, conflicts, `rebase`, `--no-ff` |
| 05 | [Remotes](05-remotes/theory.md) | `clone`, `fetch`, `pull`, `push`, tracking branches, rejected and forced pushes, a second remote |
| 06 | [Rewriting history](06-rewriting-history/theory.md) | `commit --amend`, interactive rebase, `--fixup`, splitting commits, `reset`, `revert`, `cherry-pick` |
| 07 | [Stash and worktrees](07-stash-and-worktrees/theory.md) | `stash`, `stash branch`, `worktree`, which one to use |
| 08 | [Finding bugs and lost work](08-finding-bugs-and-lost-work/theory.md) | `bisect` (including `bisect run`), `blame`, `log -S`/`-L`, `reflog`, `fsck` |
| 09 | [Hooks](09-hooks/theory.md) | `pre-commit`, `commit-msg` and `pre-push`, checking the index, `core.hooksPath`, limits |
| 10 | [Configuration and aliases](10-configuration-and-aliases/theory.md) | config levels, `includeIf`, aliases, `.gitattributes` and line endings, `.gitignore` |
| 11 | [Submodules and subtrees](11-submodules-and-subtrees/theory.md) | adding, updating, changing and removing them; which one to use |
| 12 | [Signed commits](12-signed-commits/theory.md) | SSH and GPG signing, `verify-commit`, allowed signers, signed tags, auditing a history |
| 13 | [Workflows](13-workflows/theory.md) | trunk-based development, feature and release branches, squash, Conventional Commits, semantic versions, changelogs |
| 14 | [Capstone](14-capstone/theory.md) | recover and clean up a broken repository: objects, refs, history, a leaked secret, a release |
