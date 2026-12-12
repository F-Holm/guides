#!/usr/bin/env bash
# Creates the repository of the exercise: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-cafe}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Ana"
git config user.email "ana@example.com"
commit() { git add . && git commit --quiet -m "$1"; }

echo "The best cofee in town." > README.md
printf '%s\n' "Coffee 2.00" "Tea 1.50" "Cake 3.00" > menu.txt
commit "Open the cafe"

git switch --quiet -c currency
printf '%s\n' "Coffee 2.00 EUR" "Tea 1.50 EUR" "Cake 3.00 EUR" > menu.txt
commit "Show the currency"

git switch --quiet -c summer main
echo "Juice 2.80 EUR" >> menu.txt
commit "Add juice to the menu"
echo "Open until 22:00" > hours.txt
commit "Add the summer hours"

git switch --quiet main
printf '%s\n' "Coffee 2.20" "Tea 1.50" "Cake 3.00" > menu.txt
commit "Raise the price of the coffee"

git switch --quiet -c typo
echo "The best coffee in town." > README.md
commit "Fix a typo"
git switch --quiet main

echo "Created $dir."
