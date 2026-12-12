#!/usr/bin/env bash
# Creates the repository of the exercise: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-release}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }

# Keys that only exist while this script runs. The public halves stay in team/.
keys=$(mktemp -d)
trap 'rm -rf "$keys"' EXIT
for name in ana luis mallory; do
    ssh-keygen -q -t ed25519 -N "" -C "$name@example.com" -f "$keys/$name"
done

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Marta"
git config user.email "marta@example.com"

commit() { # commit AUTHOR KEY DATE MESSAGE: KEY can be "none"
    local sign=()
    [ "$2" = none ] || sign=(-c gpg.format=ssh -c user.signingKey="$keys/$2.pub" -c commit.gpgSign=true)
    GIT_AUTHOR_NAME=$1 GIT_AUTHOR_EMAIL="${1,,}@example.com" GIT_AUTHOR_DATE="$3T12:00:00Z" \
    GIT_COMMITTER_NAME=$1 GIT_COMMITTER_EMAIL="${1,,}@example.com" GIT_COMMITTER_DATE="$3T12:00:00Z" \
        git "${sign[@]}" commit --quiet --allow-empty -m "$4"
}
mkdir team
cp "$keys/ana.pub" "$keys/luis.pub" team/
git add team
commit Ana  ana     2026-03-01 "Add the keys of the team"
commit Luis luis    2026-03-10 "Write the program"
commit Luis none    2026-04-02 "Fix a small thing"
commit Ana  ana     2026-04-05 "Write the manual"
commit Ana  mallory 2026-05-01 "Add a donation button"
commit Ana  luis    2026-05-20 "Change the price"
commit Luis luis    2026-07-15 "Send a copy of everything to a server"
commit Ana  ana     2026-07-20 "Prepare the release"

echo "Created $dir."
