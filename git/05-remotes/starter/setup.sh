#!/usr/bin/env bash
# Creates a shared repository and two clones of it: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-party}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }
mkdir -p "$dir"
cd "$dir"

git init --quiet --bare --initial-branch=main team.git
for person in ana luis; do
    git clone --quiet team.git "$person" 2> /dev/null      # hides "empty repository"
    git -C "$person" config user.name "$person"
    git -C "$person" config user.email "$person@example.com"
done
cd ana
echo "# The party" > README.md
git add README.md
git commit --quiet -m "Start planning"
git push --quiet
git -C ../luis pull --quiet

echo "Created $dir: team.git (the server), ana and luis."
