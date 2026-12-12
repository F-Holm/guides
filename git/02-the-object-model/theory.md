# 02 · The object model

## Goals

- Know the four kinds of object that a repository contains, and how they are connected.
- Understand why hashes identify contents, and what that guarantees.
- See that branches and `HEAD` are small files that point to commits.
- Create a commit by hand, with the low-level commands.

Everything in the following exercises is simpler with this model in mind. Git's everyday commands (*porcelain*) are combinations of a few low-level ones (*plumbing*).

## A database of objects

`.git/objects` is a store of immutable objects. The name of each one is the **hash of its contents**:

```console
$ echo 'hello' | git hash-object --stdin
ce013625030ba8dba906f756967f9e9ca394464a
$ printf 'blob 6\0hello\n' | sha1sum
ce013625030ba8dba906f756967f9e9ca394464a  -
```

A header with the type and the size, a zero byte, and the contents: that is all that goes into the hash. So the same contents have the same name, in any repository in the world, and any change produces another name.

| Type | Contains |
|------|----------|
| **blob** | the contents of a file. Not its name |
| **tree** | a folder: a list of modes, names, and the hashes of blobs and other trees |
| **commit** | the hash of a tree, the hashes of the parents, the author, the date, the message |
| **tag** | the hash of another object, a name and a message (*annotated* tags) |

### Looking at them

`git cat-file -t` says the type, and `-p` prints the contents. In a repository with two files and two commits:

```console
$ git cat-file -p HEAD
tree 9e029ea20b02b6c854f75e1c9af0dcd30d98a54b
parent d2762962181d7c437544acc9d69295aa1b2e5291
author Ana <ana@example.com> 1767265200 +0000
committer Ana <ana@example.com> 1767265200 +0000

Add a README
$ git cat-file -p 'HEAD^{tree}'
100644 blob ae5e354863163528256fab6c692aaada622e83bd	README.md
100644 blob d0e6fb8e04280e87f1502b5c5f43f7255a3827cb	soup.txt
$ git cat-file -p HEAD:soup.txt
water
onions
salt
pepper
```

```
 commit 541fe82 ──tree──▶ tree 9e029ea ──▶ blob ae5e354  README.md
     │                              └────▶ blob d0e6fb8  soup.txt
   parent
     ▼
 commit d276296 ──tree──▶ tree b3dd578 ──▶ blob d0e6fb8  soup.txt   (the same object)
```

Each commit points to the **complete** project. Files that did not change are the same blobs as before, so they take no extra space. `git diff` and `git show` compute the differences when you ask: Git does not store them.

### What follows from the hashes

- A commit's hash covers its tree, which covers all the files, and its parent, which covers all the history before it. Two repositories with the same commit hash have exactly the same history up to there.
- Nothing can be modified. "Changing" a commit means creating another one, with another hash, and so are all the ones after it. This is the key to exercise 06.
- A rename is a tree with another name for the same blob.
- If a disk damages an object, its name no longer matches. `git fsck` checks them all.

Git uses SHA-1, which is no longer considered secure against deliberate collisions. Git detects the known attacks, and can use SHA-256 in new repositories: `git init --object-format=sha256`.

## Names for objects

Nobody remembers hashes. A **ref** is a file with a hash in it:

```console
$ cat .git/refs/heads/main
541fe82856a9afc701f8cf8b00808bf5dff880cb
$ cat .git/HEAD
ref: refs/heads/main
```

- A **branch** is a ref in `refs/heads/`. Creating one writes 41 bytes.
- `HEAD` says where you are: normally, the name of a branch.
- `git commit` creates the commit with `HEAD`'s commit as its parent, and then writes the new hash in the branch.

A **lightweight tag** is a ref to a commit. An **annotated tag** is a ref to a tag object, with an author, a date, a message, and maybe a signature (exercise 12). Use annotated tags for versions.

### Expressions

| | |
|---|---|
| `541fe82` | the start of a hash, if it is unique |
| `main`, `v1`, `HEAD` (or `@`) | refs |
| `HEAD~3` | the first parent, three times |
| `HEAD^2` | the second parent, of a merge |
| `main@{yesterday}`, `main@{2}` | where the branch was (exercise 08) |
| `HEAD:src/app.c` | a file in that commit |
| `v1^{commit}`, `HEAD^{tree}` | follow the object until that type |
| `:/salt` | the newest commit whose message contains "salt" |

`git rev-parse` turns any of them into a hash. Quote those with `^`, `{` or `~` in shells that give them a meaning.

## The index

The index is the file `.git/index`: a list of paths, with the blob for each one.

```console
$ git ls-files --stage
100644 ae5e354863163528256fab6c692aaada622e83bd 0	README.md
100644 d0e6fb8e04280e87f1502b5c5f43f7255a3827cb 0	soup.txt
```

`git add` writes the blob at once, and puts its hash here. `git commit` turns the list into trees. The third column is 0, except during a conflict (exercise 04).

This is why a file that you added and never committed can still be recovered for a time: `git fsck --lost-found` finds blobs that nothing points to.

## A commit by hand

```sh
blob=$(echo "hello" | git hash-object -w --stdin)                        # git add, first half
tree=$(printf '100644 blob %s\thello.txt\n' "$blob" | git mktree)
commit=$(git commit-tree "$tree" -m "Say hello")                         # + -p PARENT
git update-ref refs/heads/main "$commit"
```

The modes are few: `100644` is a normal file, `100755` an executable one, `120000` a symbolic link, `040000` a folder, and `160000` a submodule (exercise 11). Git records no other permissions, no owners, and no empty folders.

## Where the objects are

New objects are *loose*: one file each, compressed with zlib, in `.git/objects/ce/013625...`. From time to time, `git gc` puts them together in a **pack**, where similar objects are stored as differences. That is an optimization of the storage. The model is still one of complete snapshots.

```console
$ git count-objects -vH
count: 7
size: 28.00 KiB
in-pack: 0
...
```

Objects that no ref can reach are deleted by `git gc`, but only after some time: by default two weeks, and between 30 and 90 days if the reflog mentions them.

## Debugging tips

- `git cat-file -p` on anything shows what it really is. `git rev-parse NAME` says which object a name means.
- `git log --graph --oneline --all` draws the commits and the refs.
- `GIT_TRACE=1 git commit ...` prints the commands that Git runs inside.
- `git fsck` after a disk problem or a crash. A damaged object can be copied from any other clone, because it has the same name there.
- A large repository: this lists the biggest objects in the history.

  ```sh
  git rev-list --objects --all |
      git cat-file --batch-check='%(objectsize) %(objecttype) %(rest)' | sort -rn | head
  ```

## Common pitfalls

- Editing files inside `.git` by hand, except to look. Use `git update-ref` and `git symbolic-ref`.
- Believing that a commit stores a diff. Commands such as `git cherry-pick` work with differences, but they compute them.
- Expecting an empty folder to be committed. Put a file in it: `.gitkeep` is a common name.
- `git show v1` prints the tag **and** the commit. `git rev-parse v1` gives the tag's hash, and not the commit's.

## Further reading

- *Pro Git*, chapter 10, "Git Internals"
- `git help gitcore-tutorial`, `git help gitrevisions`, `git help gitglossary`
