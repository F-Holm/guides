# 09 · Exercise: three hooks

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)
- `bash` ≥ 4 for the checker and the solution. On macOS, `brew install bash`. Your hooks can be in any language.

## Goal

Write three hooks that a team could share, and that handle the uncomfortable cases.

## Setup

Copy the folder [`starter/hooks`](starter/hooks) to your scratch folder. It contains three hooks that accept everything.

## Requirements

1. **`pre-commit`** refuses a commit if any file **as it will be committed**:
   - adds conflict markers, or spaces at the end of a line;
   - is bigger than 1 MB;
   - contains a private key (`-----BEGIN ... PRIVATE KEY-----`);
   - is called `*.sh`, and has a syntax error, according to `bash -n`.

   It reports all the problems, not only the first. It also works in the first commit of a repository, with names that contain spaces, and when files are deleted.

2. **`commit-msg`** requires [Conventional Commits](https://www.conventionalcommits.org):
   - the first line is `type: description`, `type(scope): description`, or either with a `!` before the colon;
   - the types are `feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`, `build`, `ci` and `chore`;
   - the first line has at most 72 characters, and the second is blank;
   - merges, reverts and fixups are accepted.

   When it refuses, it explains what is expected, and the message is not lost.

3. **`pre-push`** refuses to send commits whose message starts with `wip` (in any case), `fixup!`, `squash!` or `amend!`. It only looks at the commits that the server does not have. Deleting a remote branch is always possible.

Messages go to stderr.

## How to check it

```console
$ /path/to/guides/git/09-hooks/starter/check.sh hooks
# pre-commit
ok    accepted: the first commit
ok    refused: spaces at the end of a line
ok    refused: conflict markers
ok    refused: a file of 2 MB
ok    refused: a private key, in a file with a space in its name
ok    refused: a script with a syntax error
ok    refused: ...also if the file was corrected, but not added
ok    accepted: a correct script, with a later error that is not added
ok    accepted: deleting a file
# commit-msg
ok    accepted: feat: add the search
ok    accepted: fix(parser): accept empty files
ok    accepted: refactor(api)!: rename the fields
ok    accepted: docs: explain the search
ok    refused: Add the search
ok    refused: feature: add the search
ok    refused: feat:add the search
ok    refused: feat: xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx
ok    refused: fix: accept empty files
ok    accepted: Merge branch 'search'
ok    accepted: Revert "feat: add the search"
# pre-push
ok    accepted: normal commits
ok    refused: a WIP commit
ok    refused: a WIP commit, in a new branch
ok    accepted: a new branch without new commits
ok    refused: a fixup
ok    accepted: deleting a branch
All correct.
```

To use them in a repository of yours:

```console
$ git config core.hooksPath ~/scratch/hooks
$ git commit -m "Add a"
commit-msg: the first line is not a Conventional Commit
  Add a
Expected: type(scope): description
Types: feat, fix, docs, style, refactor, perf, test, build, ci, chore
Your message is in .git/COMMIT_EDITMSG
$ git commit -m "feat: add a"
[main (root-commit) 1c821c1] feat: add a
 1 file changed, 1 insertion(+)
 create mode 100644 a.sh
```

The solution is in [`solution/hooks`](solution/hooks).

## Questions

1. Two of the tests are about a file that is different in the index and on the disk. Which command in your hook makes the difference?
2. Commit something bad with `--no-verify`. What would you need in order to make that impossible?
3. After a refused commit, how do you recover the long message that you had written?
4. What does `pre-push` receive on stdin when you run `git push origin main v1.0`?

## Stretch goals

- Write a `prepare-commit-msg` that starts the message with the number of the ticket in the branch's name, such as `feature/APP-123-search`.
- Write the same checks for the [pre-commit](https://pre-commit.com) tool.
- Install `pre-receive` in a bare repository, and refuse there what your hooks refuse. Push with `--no-verify`.
