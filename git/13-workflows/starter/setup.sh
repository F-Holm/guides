#!/usr/bin/env bash
# Creates the repository of the exercise: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-shop}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Ana"
git config user.email "ana@example.com"
commit() { git add . && git commit --quiet -m "$@"; }

echo "cart" > cart.txt
echo "round down" > price.txt
commit "feat: add the cart"
echo "card" > payment.txt
commit "feat(payment): accept cards"
git tag -a v1.2.0 -m "v1.2.0"

echo "manual" > manual.txt
commit "docs: write the manual"
echo "search" > search.txt
commit "feat(search): search by name"
git switch --quiet -c feature/coupons
echo "coupon" > coupons.txt
commit "wip"
echo "coupon: 10 %" > coupons.txt
commit "it works"
echo "cart, with coupons" > cart.txt
commit "fix tests"
git switch --quiet -c fix/rounding main
echo "round to the nearest cent" > price.txt
commit "fix(price): round to the nearest cent"
git switch --quiet main
echo "search: ignore the case" > search.txt
commit "fix(search): ignore the case"

echo "Created $dir."
