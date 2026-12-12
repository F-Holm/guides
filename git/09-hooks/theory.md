# 09 · Hooks

## Goals

- Run your own checks when you commit and when you push.
- Know what each hook receives, and how it refuses.
- Share hooks with a team, and know their limits.

## What a hook is

A hook is a program that Git runs at a certain moment. It is in `.git/hooks/`, its name says when it runs, and it must be executable. It can be written in any language.

```sh
#!/bin/sh
# .git/hooks/pre-commit
echo "no"
exit 1
```

```console
$ chmod +x .git/hooks/pre-commit
$ git commit -m "Try"
no
$ echo $?
1
```

Most `pre-` hooks, and `commit-msg`, can **refuse**: any exit code other than 0 cancels the operation. Without the permission to execute, Git only prints a hint and goes on:

```console
hint: The '.git/hooks/pre-commit' hook was ignored because it's not set as executable.
```

A new repository has examples there, whose names end in `.sample`.

## The useful ones

| Hook | Runs | Receives |
|------|------|----------|
| `pre-commit` | before asking for the message | nothing |
| `prepare-commit-msg` | before opening the editor | the file with the message, and where it came from |
| `commit-msg` | after writing the message | the file with the message |
| `post-commit` | after the commit; cannot refuse | nothing |
| `pre-rebase` | before a rebase | the upstream, and the branch |
| `post-checkout`, `post-merge` | after a switch, or a merge | old and new commits; a flag |
| `pre-push` | before sending | the remote's name and URL; on stdin, one line for each ref |
| `pre-receive`, `update`, `post-receive` | **on the server**, when somebody pushes | the refs |

They run in the top folder of the working tree.

## pre-commit: check the index

What will be committed is in the index, and the files of the working tree can be different. This is the most common mistake in hooks: the tool reads the file on the disk, which you have already corrected, but not added.

| | |
|---|---|
| `git diff --cached --name-only --diff-filter=ACMR -z` | the files that this commit adds or changes |
| `git show ":$file"` | a file's contents **in the index** |
| `git diff --cached --check` | conflict markers, and spaces at the end of new lines |

```sh
git diff --cached --name-only --diff-filter=ACMR -z |
    while IFS= read -r -d '' file; do
        case $file in *.sh) git show ":$file" | bash -n || echo "$file: syntax error" ;; esac
    done
```

Without `D` in the filter, deleted files do not appear, and there would be nothing to read. `-z` separates the names with zero bytes, so spaces and other strange characters are not a problem.

It must be **fast**: a second or two. Format and lint only the files that change, and leave the tests for `pre-push` and for the server. People turn off slow hooks.

## commit-msg

The argument is a file, `.git/COMMIT_EDITMSG`. Read it to refuse, or change it, for example to add the number of a ticket. `git stripspace --strip-comments` removes the lines that start with `#`. Let through the messages that Git writes itself: `Merge ...`, `Revert ...`, `fixup! ...`.

## pre-push

On stdin there is one line for each branch or tag:

```
refs/heads/main 4f3c... refs/heads/main 91ab...
^ local ref     ^ hash  ^ remote ref    ^ what the server has
```

A hash of zeros means "nothing": on the right, the branch is new; on the left, it is being deleted. The commits that would be sent are `REMOTE..LOCAL`, or, for a new branch, `LOCAL --not --remotes=origin`.

## Sharing them

`.git` is not cloned, and hooks are programs: Git does not install other people's programs on your machine without asking. The usual way is to keep them in the repository, and let each person turn them on:

```sh
mkdir .githooks                         # committed, like any other file
git config core.hooksPath .githooks     # once for each clone
```

Or with a tool, which also installs and updates the linters: [pre-commit](https://pre-commit.com) (a file `.pre-commit-config.yaml`, for any language), husky (Node.js), or lefthook.

## The limits

`git commit --no-verify` and `git push --no-verify` skip the client's hooks. So they are a help, to find mistakes early, and **not a security measure**. What must always be true is checked on the server: in a `pre-receive` hook, or with CI and protected branches (the [GitHub guide](../../github/README.md)).

## Debugging tips

- Run it directly: `.git/hooks/pre-commit; echo $?`. For `pre-push`, give it a line on stdin.
- `GIT_TRACE=1 git commit ...` shows which hooks run.
- Add `set -x` after the first line of a shell hook.
- `git hook run pre-commit` runs it as Git would.
- **It does not run**: is it executable? Is the name right, without an extension? Does `git config core.hooksPath` point to another folder?
- **"command not found" only in the hook**: programs with a graphical interface start Git with another `PATH`.

## Common pitfalls

- Checking the working tree, and not the index.
- A hook that formats the files and runs `git add` on them. It also commits the changes that you had decided not to stage.
- Git commands inside a hook that act on another repository: Git sets `GIT_DIR` and `GIT_INDEX_FILE` in the hook's environment. Unset them first.
- In Windows, a hook with CRLF line endings fails with a strange "not found" (exercise 10).
- Waiting for an answer from the keyboard. Stdin is not the terminal.

## Further reading

- `git help githooks`: the complete list, with what each one receives
- *Pro Git*, chapter 8.3 and 8.4
