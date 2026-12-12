#!/usr/bin/env bash
# Makes two commits and a tag without `git add`, `git commit` or `git tag`:
# solution/build.sh [DIR]
set -euo pipefail
dir=${1:-plumbing}

# With a fixed identity and fixed dates, every hash is predictable.
export GIT_AUTHOR_NAME=Ana GIT_AUTHOR_EMAIL=ana@example.com
export GIT_COMMITTER_NAME=Ana GIT_COMMITTER_EMAIL=ana@example.com
export GIT_AUTHOR_DATE="1767261600 +0000" GIT_COMMITTER_DATE="1767261600 +0000"

git init --quiet --initial-branch=main "$dir"
cd "$dir"

# 1. Blobs: contents, without names. -w writes the object.
hello=$(echo "hello" | git hash-object -w --stdin)
script=$(printf '#!/bin/sh\necho hi\n' | git hash-object -w --stdin)

# 2. Trees: names, modes, and the objects that they refer to. A folder is
#    another tree, so the inner one comes first.
bin=$(printf '100755 blob %s\thi.sh\n' "$script" | git mktree)
first=$(printf '100644 blob %s\thello.txt\n' "$hello" | git mktree)
second=$(printf '100644 blob %s\thello.txt\n040000 tree %s\tbin\n' "$hello" "$bin" | git mktree)

# 3. Commits: a tree, the parents, the author, and a message.
one=$(git commit-tree "$first" -m "Say hello")
two=$(git commit-tree "$second" -p "$one" -m "Add a script")

# 4. Refs: names for commits. HEAD already says refs/heads/main.
git update-ref refs/heads/main "$two"

# 5. An annotated tag is one more object, and a ref that points to it.
tag=$(printf 'object %s\ntype commit\ntag v1\ntagger Ana <ana@example.com> 1767261600 +0000\n\nFirst version\n' "$one" | git mktag)
git update-ref refs/tags/v1 "$tag"

# The index and the working tree are still empty. Fill them from HEAD.
git reset --quiet --hard

git log --format='%h %s%d'
