#!/usr/bin/env bash
# Creates a repository and breaks it: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-atlas}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }
mkdir -p "$dir"
cd "$dir"

git init --quiet --bare --initial-branch=main server.git
git init --quiet --initial-branch=main work
cd work
git config user.name "Ana"
git config user.email "ana@example.com"
git config gc.auto 0
commit() { git add . && git commit --quiet -m "$@"; }

echo "Argentina,46" > countries.csv
commit "feat: start the atlas"
echo "Rosario" > cities.csv
echo "TOKEN=9f2c-do-not-share" > deploy.env
commit "feat: add the cities"
echo "Chile,91" >> countries.csv
commit "asdf"
echo "Each line is NAME,MILLIONS." > README.md
commit "docs: explain the format"

git switch --quiet -c maps
echo "map of Argentina" > maps.txt
commit "feat: add the maps"
echo "map of Chile" >> maps.txt
commit "feat: add the map of Chile"
git switch --quiet main

# A copy from last week, in another disk.
git clone --quiet --no-local . ../backup

git config user.email "ana@laptop.local"            # a new computer, badly configured
echo "Parana" > rivers.csv
commit "wip"
echo "Uruguay" >> rivers.csv
commit "feat: add the rivers"
git rm --quiet deploy.env
commit "chore: remove the token"
printf '%s\n' "Argentina,46" "Chile,20" > countries.csv
commit "fix: correct the population of Chile"

# The power cut, while Git was writing.
object() { local h; h=$(git rev-parse "$1"); echo ".git/objects/${h:0:2}/${h:2}"; }
old=$(object "main~7:countries.csv")                # an old version of a file
new=$(object "main:rivers.csv")                     # the current version of another one
chmod u+w "$old" "$new"
head -c 20 /dev/zero > "$old"
rm "$new"
head -c 41 /dev/zero > .git/refs/heads/maps
head -c 20 .git/index > .git/index.lock
mv .git/index.lock .git/index
touch .git/index.lock
: > .git/HEAD

echo "Created $dir: work (broken), backup (a clone from last week) and server.git (empty)."
