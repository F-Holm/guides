#!/usr/bin/env bash
# Creates the repository of the exercise: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-greeter}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Ana"
git config user.email "ana@example.com"
commit() { git add . && git commit --quiet -m "$1"; }

echo "Helo, %s!" > greeting.txt
echo "red" > colors.txt
commit "Greet people"
git tag v1

# An idea from some months ago, forgotten in the stash.
printf '%s\n' "red" "green" > colors.txt
git stash push --quiet -m "an old idea: more colors"

printf '%s\n' "dark red" "dark blue" > colors.txt
commit "Change the colors"
echo "help: greeter NAME" > help.txt
commit "Add the help"

# The work in progress: something staged, something not, and a new file.
git switch --quiet -c search
echo "search by name" > search.txt
commit "Start the search"
echo "search by age" >> search.txt
git add search.txt
echo "help: greeter --search NAME" >> help.txt
echo "try with: Zoe" > ideas.txt

echo "Created $dir."
