# 02 · Exercise: commits without `git commit`

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git` (Fedora), `brew install git` (macOS)
- For the second part, a language that can decompress zlib and compute SHA-1. The solution uses Perl, which Git itself needs.

## Goal

Build a small history with the low-level commands, and then read Git's files without Git.

## Part 1: writing objects

Create a repository called `plumbing`. **Do not use** `git add`, `git commit` or `git tag`. These are enough: `hash-object`, `mktree`, `commit-tree`, `mktag`, `update-ref`, and `reset --hard` at the end.

1. A first commit, `Say hello`, with a file `hello.txt` that contains `hello` and a newline.
2. A second commit, `Add a script`, which also has an executable file `bin/hi.sh`:

   ```sh
   #!/bin/sh
   echo hi
   ```

3. The branch `main` points to the second commit.
4. An **annotated** tag `v1`, with the message `First version`, points to the first commit.

Use this identity and date, so that your hashes are the same as everybody's:

```sh
export GIT_AUTHOR_NAME=Ana GIT_AUTHOR_EMAIL=ana@example.com
export GIT_COMMITTER_NAME=Ana GIT_COMMITTER_EMAIL=ana@example.com
export GIT_AUTHOR_DATE="1767261600 +0000" GIT_COMMITTER_DATE="1767261600 +0000"
```

The branch must point to `dec6cd6`. If yours is different, compare the objects one by one, starting with the blobs.

## Part 2: reading objects

Write a program, `git-read HASH`, that prints an object **by reading the file in `.git/objects`**, without running Git. It must:

- decompress it, and check that its SHA-1 is its name;
- separate the header from the contents, and check the size;
- print blobs, commits and tags as they are, and trees as lines of mode, hash and name. In a tree, each entry is `MODE NAME`, a zero byte, and the **20 bytes** of the hash, with no separator.

## How to check it

```console
$ /path/to/guides/git/02-the-object-model/starter/check.sh plumbing
ok    hello.txt
ok    the tree of the first commit
ok    the tree of the second commit
ok    bin/hi.sh can be executed
ok    the first commit
ok    the second commit
ok    the tag is an object
ok    the tag points to the first commit
ok    HEAD is on main
ok    the working tree matches
ok    the repository is sound
All correct.
```

```console
$ cd plumbing
$ git-read.pl $(git rev-parse 'main^{tree}')
tree, 67 bytes
040000 db26670035fd4cf5eedd377f1c1b85e346c675de bin
100644 ce013625030ba8dba906f756967f9e9ca394464a hello.txt
$ git-read.pl $(git rev-parse v1)
tag, 128 bytes
object 70285ed93b279a2529ef2f126d90aaff98efc9b7
type commit
tag v1
tagger Ana <ana@example.com> 1767261600 +0000

First version
```

The solutions are [`solution/build.sh`](solution/build.sh) and [`solution/git-read.pl`](solution/git-read.pl).

## Questions

1. Create a new repository elsewhere, and commit a file `greeting.md` that contains `hello`. What is the hash of its blob? Why?
2. Change one letter of the first commit's message, and build everything again. Which hashes change, and which do not?
3. Before the final `reset --hard`, what does `git status` say? Explain each line with the three places of exercise 01.
4. Run `git gc`, and then `git-read`. What happened to the files? What would your program need in order to find them?
5. Write `main`'s hash in `.git/HEAD` with `git update-ref --no-deref HEAD main`. What does `git status` say now? (It is the subject of exercise 03.)

## Stretch goals

- Find a blob that no commit uses: `git add` a file, change it, add it again, and look for the first version with `git fsck`.
- Build a merge commit with `commit-tree` and two `-p`, and look at it with `git log --graph`.
- Extend `git-read` so that it accepts a branch's name and the first digits of a hash.
