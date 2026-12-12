#!/usr/bin/env bash
# Creates the repository of the exercise: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-wordcount}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Ana"
git config user.email "ana@example.com"
commit() { git add . && git commit --quiet -m "$1"; }

echo "# wordcount" > README.md
commit "Start the project"
echo "license: none, do not use" > LICENSE
commit "Add a license"
echo "Counts words." >> README.md
commit "Describe the project"
git tag published                   # everything up to here is on the server

git switch --quiet -c empty-files
echo "empty: print 0" > empty.txt
commit "Handle empty files"
echo "colors: rainbow" > colors.txt
commit "Print in colors"

git switch --quiet -c parser main
printf '%s\n' "read a lin" "split it" > parser.txt
commit "Add the paser"
printf '%s\n' "print the total" > printer.txt
commit "Add the printer"
printf '%s\n' "read a line" "split it" > parser.txt
commit "fix"
echo "print everything, to see what happens" > debug.txt
commit "debug, delete me"
echo "test: 2 words" > tests.txt
echo "Usage: wordcount FILE" > usage.txt
commit "Tests and docs"

echo "print a newline at the end" >> printer.txt         # not committed
echo "Created $dir."
