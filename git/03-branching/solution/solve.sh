#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
cd "${1:-site}"

# 1. A branch here keeps the commit. The untracked file does not matter.
git switch --quiet -c dark-theme

# 2. Rename.
git branch -m bolg blog

# 3. The untracked second.html comes along, because blog has no such file.
git switch --quiet blog
git add second.html
git commit --quiet -m "Add the second post"

# 4. -d refuses to delete a branch with commits that are not merged. This one is.
git switch --quiet main
git branch -d contact

# 5. The second argument is where the branch starts: here, the commit without parents.
git branch fix-title "$(git rev-list --max-parents=0 main)"

# 6. -f moves a branch that already exists, without touching the working tree.
git branch -f experiment main

git log --graph --oneline --all
