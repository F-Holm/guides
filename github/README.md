# GitHub CLI

> **Status: planned.** This README lists the dependencies and the planned exercises. The exercises will follow the same layout as the [C guide](../c/README.md). They use a test repository of your own on GitHub; each `solution/` will hold the `gh` commands and workflow files.

A guide to working with GitHub from the terminal with `gh`: repositories, issues, pull requests and reviews, GitHub Actions, releases, the REST and GraphQL APIs, secrets, and extending `gh` with aliases and extensions.

## Dependencies

| Tool | Used for |
|------|----------|
| `gh` ≥ 2.50 | the GitHub CLI |
| `git` | see the [Git guide](../git/README.md) |
| `jq` | processing `gh api` output (`gh` also has `--jq`) |
| a GitHub account | all exercises |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `github/github.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is Ubuntu 24.04 with `gh`, git and jq. Log in once inside the container with `gh auth login`. The login is stored in the container, so a rebuild asks for it again.
- The exercises create repositories, issues and pull requests on your GitHub account: use a throwaway test repository.

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2** (GitHub's apt repository)

```sh
sudo mkdir -p -m 755 /etc/apt/keyrings
curl -fsSL https://cli.github.com/packages/githubcli-archive-keyring.gpg \
    | sudo tee /etc/apt/keyrings/githubcli-archive-keyring.gpg > /dev/null
echo "deb [arch=$(dpkg --print-architecture) signed-by=/etc/apt/keyrings/githubcli-archive-keyring.gpg] https://cli.github.com/packages stable main" \
    | sudo tee /etc/apt/sources.list.d/github-cli.list > /dev/null
sudo apt update && sudo apt install gh jq
```

**Fedora**

```sh
sudo dnf install gh jq
```

**macOS** (Homebrew)

```sh
brew install gh jq
```

**Authenticate**

```sh
gh auth login          # choose GitHub.com, HTTPS, and log in with a browser
gh auth setup-git      # let git use gh's credentials
```

### Check your setup

```sh
gh --version && gh auth status
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | Authentication and configuration | `gh auth`, scopes, `gh config`, multiple accounts |
| 02 | Repositories | `gh repo create/clone/fork/view/edit`, templates |
| 03 | Issues | `gh issue create/list/view/close`, labels, assignees, search |
| 04 | Pull requests | `gh pr create/checkout/diff/merge`, drafts, auto-merge |
| 05 | Reviews | `gh pr review`, comments, required checks |
| 06 | GitHub Actions | `gh workflow`, `gh run list/view/watch/rerun`, a CI workflow |
| 07 | Debugging Actions | `gh run view --log-failed`, step debug logging (`ACTIONS_STEP_DEBUG`) |
| 08 | Releases | `gh release create`, assets, generated notes |
| 09 | The API | `gh api` for REST and GraphQL, pagination, `--jq` |
| 10 | Gists | `gh gist create/list/edit` |
| 11 | Secrets and variables | `gh secret`, `gh variable`, environments |
| 12 | Aliases and extensions | `gh alias`, installing and writing an extension |
| 13 | Projects | `gh project`, items and fields |
| 14 | Capstone | automate a release: CI, a tagged release with assets, and notes |
