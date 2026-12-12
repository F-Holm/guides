#!/usr/bin/env bash
# Solves the repositories that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
cd "${1:-party}"
run() { echo "--- $1: ${*:2}"; git -C "$@"; }       # run WHO COMMAND...

# 1. Ana works and pushes.
printf '%s\n' "Marta" "Pedro" > ana/guests.txt
run ana add guests.txt
run ana commit --quiet -m "Write the list of guests"
run ana push

# 2. Luis does not know yet. His push is rejected.
printf '%s\n' "Pizza" "Cake" > luis/menu.txt
run luis add menu.txt
run luis commit --quiet -m "Write the menu"
run luis push || echo "(rejected, as expected)"
run luis pull --rebase
run luis push

# 3. A shared branch. -u remembers the remote branch, for later pushes and pulls.
run luis switch -c music
echo "Rock" > luis/music.txt
run luis add music.txt
run luis commit --quiet -m "Choose the music"
run luis push -u origin music

# 4. After the fetch, `switch music` creates a local branch that follows origin/music.
run ana fetch
run ana switch music
echo "The Blue Danube" >> ana/music.txt
run ana commit --quiet -am "Add a waltz"
run ana push

# 5. Luis brings Ana's commit, merges, and cleans up.
run luis pull --ff-only
run luis switch main
run luis merge --no-ff --no-edit music
run luis push
run luis push origin --delete music
run luis branch -d music

# 6. --prune deletes origin/music, which no longer exists on the server.
run ana switch main
run ana pull --ff-only --prune
run ana branch -d music

# 7. Tags are not pushed by default.
run luis tag -a v1 -m "The plan is ready"
run luis push origin v1

# 8. A second remote.
git init --quiet --bare --initial-branch=main backup.git
run luis remote add backup ../backup.git
run luis push backup main v1

run luis log --graph --oneline --all
