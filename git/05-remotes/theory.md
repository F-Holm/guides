# 05 · Remotes

## Goals

- Clone a repository, and exchange commits with `fetch`, `pull` and `push`.
- Understand remote-tracking branches, and the upstream of a branch.
- Solve a rejected push.
- Know when a forced push is acceptable, and how to do it safely.

## Every copy is complete

`git clone` copies the whole history. There is no technical difference between your copy and the server's: the server is where the team agreed to meet. A server's repository is usually **bare**: only the contents of `.git`, with no working tree.

A remote can be a URL or a folder, which is perfect for practising:

```console
$ git clone team.git ana
Cloning into 'ana'...
done.
$ cd ana
$ git remote -v
origin	/home/ana/scratch/team.git (fetch)
origin	/home/ana/scratch/team.git (push)
```

| URL | |
|---|---|
| `git@github.com:ana/app.git` | SSH, with your key |
| `https://github.com/ana/app.git` | HTTPS, with a token |
| `/srv/git/app.git`, `file:///srv/git/app.git` | a folder |

A remote is a name for a URL. `clone` creates one, `origin`. Add others with `git remote add NAME URL`.

## Three branches with similar names

```console
$ git branch -a
* main
  remotes/origin/HEAD -> origin/main
  remotes/origin/main
```

1. `main`, in your repository: yours.
2. `main`, on the server.
3. `origin/main`, in your repository: the **remote-tracking branch**, which remembers where the server's `main` was **the last time that you asked**. You do not commit on it. `fetch` and `push` move it.

`git status` compares 1 and 3, without using the network. "Your branch is up to date" means "as far as I know".

## Fetch, pull, push

| | |
|---|---|
| `git fetch` | download new commits, and move `origin/*`. Never touches your branches or files |
| `git pull` | `fetch`, and then a merge (or a rebase) of the upstream in your branch |
| `git push` | upload your commits, and move the server's branch |

`git fetch` is always safe. Then you can look before you integrate:

```sh
git fetch
git log --oneline ..@{u}        # what the others did
git log --oneline @{u}..        # what I have not pushed
```

### The upstream

Each local branch can have an upstream: the remote branch that it follows. `@{u}` means that branch. `git branch -vv` shows them:

```console
$ git branch -vv
* main 7d1c776 [origin/main] Start the project
```

The first push of a new branch sets it, with `-u`:

```console
$ git push -u origin feature
To /home/ana/scratch/team.git
 * [new branch]      feature -> feature
branch 'feature' set up to track 'origin/feature'.
```

After `git config --global push.autoSetupRemote true`, a plain `git push` is enough.

To work on a branch that somebody else pushed: `git fetch`, and `git switch feature`. If there is no local `feature`, Git creates one that follows `origin/feature`.

## A rejected push

Ana pushed while Luis was working. A push only accepts a **fast-forward**: the server's branch must be an ancestor of the new one, so that no commit is lost.

```console
$ git push
 ! [rejected]        main -> main (fetch first)
error: failed to push some refs to '/home/ana/scratch/team.git'
$ git fetch
$ git status
On branch main
Your branch and 'origin/main' have diverged,
and have 1 and 1 different commits each, respectively.
```

Luis integrates first, and pushes again. He has not shared his commit, so a rebase is fine, and leaves a clean history:

```console
$ git pull --rebase
Successfully rebased and updated refs/heads/main.
$ git log --oneline --graph --all
* 0f6badd Add c
* 1dae00c Add b
* 7d1c776 Start the project
$ git push
   1dae00c..0f6badd  main -> main
```

Without options, `git pull` refuses to choose for you when the branches have diverged: "Need to specify how to reconcile divergent branches". Decide once:

```sh
git config --global pull.rebase true     # always rebase my commits
git config --global pull.ff only         # or: fail, and let me decide
```

## Forced pushes

If you amend or rebase commits that you had already pushed (exercise 06), the new ones are not descendants of the old ones, and the push is rejected. On a branch that only you use, replacing it is right:

```console
$ git push --force-with-lease
 + 96af026...f726e76 feature -> feature (forced update)
```

`--force-with-lease` checks that the server's branch is still where your `origin/feature` says. If somebody pushed in the meantime, it fails. Plain `--force` would delete their commits. Two warnings:

- A `git fetch` in between, also an automatic one from your editor, updates `origin/feature`, and defeats the check. `--force-if-includes` adds another one for that case.
- Never force-push `main`, or any branch that others use. Servers can forbid it.

## Cleaning up

- `git push origin --delete feature` deletes the branch on the server.
- `git fetch --prune` deletes your `origin/*` branches that no longer exist there. `git config --global fetch.prune true` does it always. Your local branches stay.

Tags are not pushed with the commits. Push one with `git push origin v1`, or use `git push --follow-tags`, which sends the annotated tags of the commits being pushed.

## Large repositories

```sh
git clone --depth 1 URL                     # only the last commit: good for CI
git clone --filter=blob:none URL            # all the commits, and the files when needed
git clone --single-branch --branch v2 URL
```

## Debugging tips

- `git remote show origin` asks the server, and summarizes every branch: what is new, what is stale, what a pull and a push would do.
- `git ls-remote` lists the refs of a server, even without a clone.
- `git push --dry-run` shows what would happen.
- `GIT_TRACE=1 GIT_CURL_VERBOSE=1 git fetch` for HTTPS problems, and `GIT_SSH_COMMAND="ssh -v" git fetch` or `ssh -T git@github.com` for SSH.
- **"src refspec main does not match any"**: there is no such local branch. Often, there are no commits yet.
- **"refusing to merge unrelated histories"**: both repositories started on their own, for example one with a README created on the website. `git pull --rebase` puts your commits on top of it.

## Common pitfalls

- `git pull` with uncommitted changes. Commit or stash first (exercise 07).
- Reacting to a rejected push with `--force`.
- Pushing to a branch that is checked out in a repository that is not bare. Git refuses, because that working tree would no longer match.
- Trusting `git status` about the server without a `fetch`.

## Further reading

- *Pro Git*, chapters 2.5 and 3.5
- `git help fetch`, `git help push`, `git help remote`
