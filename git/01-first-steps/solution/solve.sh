#!/usr/bin/env bash
# Builds the repository of the exercise: solution/solve.sh [DIR]
set -euo pipefail
dir=${1:-recipes}

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Ana"              # --local is the default when writing
git config user.email "ana@example.com"

echo "# Recipes" > README.md
git add README.md
git commit --quiet -m "Add a README"

printf '%s\n' "Soup" "----" "1 l of water" "2 onions" "5 spoons of salt" "" "Boil for an hour." > soup.txt
printf '%s\n' "Bread" "-----" "500 g of flour" "300 ml of water" > bread.txt
git add soup.txt bread.txt
git commit --quiet -m "Add the soup and bread recipes"

# Two unrelated changes in the same file...
sed -i.bak -e 's/5 spoons of salt/1 spoon of salt/' -e '$a\
Add pepper at the end.' soup.txt && rm soup.txt.bak
# ...become two commits. `git add -p` shows each part (hunk) of the diff, and
# asks. They are close, so it shows them as one: s splits it, y takes the first
# half, and n leaves the second. Here the answers come from a pipe.
printf 's\ny\nn\n' | git add --patch soup.txt > /dev/null
git commit --quiet -m "Fix the amount of salt in the soup"
git add soup.txt
git commit --quiet -m "Add pepper to the soup"

echo "Grandma says: more garlic" > notes.txt
echo "notes.txt" > .gitignore
git add .gitignore
git commit --quiet -m "Ignore the private notes"

git mv bread.txt focaccia.txt           # renames the file, and stages the change
git commit --quiet -m "Rename bread.txt to focaccia.txt"

git rm --quiet README.md                # deletes the file, and stages the change
git commit --quiet -m "Remove the README"

git log --oneline --stat
