#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
cd "${1:-cafe}"
export GIT_EDITOR=true        # accept every proposed message without an editor

# 1. typo starts where main is, so main only has to move forward.
git merge --ff-only typo

# 2. Both sides changed the coffee's line. merge stops with an error...
git merge currency || true
# ...and this is the resolution: the new price, with the currency.
printf '%s\n' "Coffee 2.20 EUR" "Tea 1.50 EUR" "Cake 3.00 EUR" > menu.txt
git add menu.txt
git merge --continue

# 3. Replay the two commits of summer on top of main. The first one conflicts,
#    because it adds a line right after one that main has changed.
git switch --quiet summer
git rebase main || true
printf '%s\n' "Coffee 2.20 EUR" "Tea 1.50 EUR" "Cake 3.00 EUR" "Juice 2.80 EUR" > menu.txt
git add menu.txt
git rebase --continue
git switch --quiet main
git merge --ff-only summer

# 4. A merge commit on purpose, to keep the branch visible in the history.
git switch --quiet -c contact
echo "hello@cafe.example" > contact.txt
git add contact.txt
git commit --quiet -m "Add the contact address"
git switch --quiet main
git merge --no-ff contact

git log --graph --oneline --all
