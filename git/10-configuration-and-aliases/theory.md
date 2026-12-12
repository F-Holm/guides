# 10 · Configuration and aliases

## Goals

- Know where the configuration is, and which value wins.
- Use different settings for different folders.
- Write aliases.
- Control line endings with `.gitattributes`, and ignored files with `.gitignore`.

## Levels

| Level | File | Option |
|-------|------|--------|
| system | `/etc/gitconfig` | `--system` |
| global: your user | `~/.gitconfig`, or `~/.config/git/config` | `--global` |
| local: the repository | `.git/config` | `--local` (the default when writing) |
| one command | `git -c key=value COMMAND` | |

Git reads them in this order, and the last value wins. To find out where a value comes from:

```console
$ git config --show-origin --show-scope user.email
global	file:/home/ana/.gitconfig	ana@home.example
```

The files are text, and you can edit them: `git config --global --edit`.

```ini
[user]
	name = Ana
	email = ana@home.example
[pull]
	ff = only
[url "git@github.com:"]
	insteadOf = https://github.com/
```

`pull.ff` is the key `ff` of the section `pull`. Git 2.46 added subcommands that are clearer, `git config list`, `get` and `set`, and the older forms continue to work.

### Useful settings

| | |
|---|---|
| `init.defaultBranch main` | the first branch of new repositories |
| `pull.ff only`, or `pull.rebase true` | exercise 05 |
| `push.autoSetupRemote true` | no need for `-u` in the first push |
| `fetch.prune true` | forget deleted remote branches |
| `merge.conflictStyle zdiff3` | exercise 04 |
| `rerere.enabled true` | remember how you resolved conflicts |
| `rebase.autoSquash true`, `rebase.autoStash true` | exercises 06 and 07 |
| `diff.algorithm histogram`, `diff.colorMoved default` | clearer diffs |
| `branch.sort -committerdate` | recent branches first |
| `core.editor "code --wait"` | the editor |

### Conditional includes

Personal and work repositories need different identities. Instead of configuring each one, include a file that depends on the folder:

```ini
[includeIf "gitdir:~/work/"]
	path = ~/.gitconfig-work
```

The `/` at the end means "and everything below". Put it at the end of the file, because what comes later wins. There are also conditions by branch, `onbranch:`, and by the URL of a remote, `hasconfig:remote.*.url:`.

## Aliases

```sh
git config --global alias.last 'log -1 --stat'
git last
```

What you write after the alias is added at the end: `git last main` works. If the value starts with `!`, it is a shell command, and runs **in the top folder of the repository**:

```ini
[alias]
	root = !pwd
	amend = commit --amend --no-edit
	save = "!f() { git add -A && git commit -m \"${1:-wip}\"; }; f"
```

With a function, as in `save`, the arguments are `$1`, `$2`... Inside double quotes in the file, `\"` is a quote.

An alias cannot replace an existing command: `alias.commit` is ignored. For anything longer, write a program called `git-something` and put it in your `PATH`. `git something` will find it.

## Line endings

Windows ends the lines with CRLF, and other systems with LF. If each person commits their own, whole files appear as changed, and shell scripts stop working. The solution is **LF in the repository**, and on the disk what each system needs. It is the project that decides, and not each person, in a file called `.gitattributes` that is committed:

```gitattributes
*       text=auto
*.sh    text eol=lf
*.bat   text eol=crlf
*.png   binary
```

| | |
|---|---|
| `text=auto` | if it looks like text, store it with LF |
| `text eol=lf` | LF on the disk too, on all systems |
| `text eol=crlf` | CRLF on the disk, and LF in the repository |
| `binary` | do not convert, and do not show differences or merge |

To see what each file has in the index (`i/`) and in the working tree (`w/`):

```console
$ git ls-files --eol
i/lf    w/lf    attr/text=auto        	readme.txt
i/lf    w/crlf  attr/text eol=crlf    	run.bat
i/lf    w/lf    attr/text eol=lf      	run.sh
```

The rules apply when a file is added. After writing them in an old project, apply them to everything, once, in a commit of its own:

```sh
git add --renormalize .
git commit -m "Normalize the line endings"
```

The setting `core.autocrlf`, which many pages recommend, does something similar, but it depends on each person. With `.gitattributes`, it is not needed.

Attributes have other uses: `*.lock -diff` hides the differences of a generated file, `*.md diff=markdown` improves the titles of each part of a diff, and `docs/ export-ignore` leaves a folder out of `git archive`. Git LFS is also an attribute: `*.psd filter=lfs`.

## Ignored files

| Pattern | Ignores |
|---------|---------|
| `*.log` | in any folder |
| `/build/` | only the folder at the top |
| `build/` | any folder with that name |
| `doc/*.txt` | in `doc`, but not deeper |
| `doc/**/*.txt` | at any depth |
| `!important.log` | an exception: do **not** ignore it |

The last matching line wins. One limit: if a **folder** is ignored, Git does not look inside, and no exception can bring a file back. Ignore the contents, `uploads/*`, and not the folder, `uploads/`:

```gitignore
/uploads/*
!/uploads/.gitkeep
```

There are three places: `.gitignore`, committed, for what the project generates; `~/.config/git/ignore`, for what **your** editor and your system create; and `.git/info/exclude`, for this clone only.

It only affects files that are not followed. To stop following one:

```sh
git rm --cached -r build      # keeps the files on your disk
```

But in the other clones, the next pull **deletes** them, as with any other deleted file.

## Debugging tips

- `git check-ignore -v FILE` says which line of which file ignores it, and `git status --ignored` lists what is ignored.
- `git check-attr -a FILE` lists the attributes of a file.
- `GIT_TRACE=1 git last` shows what an alias really runs.
- To rule out your configuration: `GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 git ...`.
- **`bad interpreter: /bin/sh^M`**, or `not found` for a script that is there: the script has CRLF endings. `cat -A` shows them as `^M$`.

## Common pitfalls

- Configuring `user.email` without `--global`, and wondering why other repositories do not have it.
- A `#` in an alias without quotes: the rest of the line is a comment.
- Adding a file to `.gitignore` when it is already followed, and expecting an effect.
- A secret in `.gitignore` that was committed before. It is in the history (exercise 06).

## Further reading

- *Pro Git*, chapters 8.1, 8.2 and 2.7
- `git help config`, `git help gitattributes`, `git help gitignore`
- [github.com/github/gitignore](https://github.com/github/gitignore): templates for every language
