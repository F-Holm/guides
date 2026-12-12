#!/usr/bin/env bash
# Creates the repository of the exercise: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-site}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Ana"
git config user.email "ana@example.com"
commit() { git add . && git commit --quiet -m "$1"; }

echo "<h1>Hello</h1>" > index.html
commit "Add the home page"
git branch experiment

git switch --quiet -c contact
echo "ana@example.com" > contact.html
commit "Add the contact page"
git switch --quiet main
git merge --quiet contact

echo "body { color: black }" > style.css
commit "Add a style sheet"

git switch --quiet -c bolg
echo "First post" > first.html
commit "Add the first post"

# Now the accident: a commit on no branch, and a file that belongs to another one.
git switch --quiet --detach main
echo "body { color: white; background: black }" > style.css
commit "Try a dark theme"
echo "Second post" > second.html

echo "Created $dir."
