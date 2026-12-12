#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./party)
set -u
cd "${1:-party}" || exit 1
fails=0
check() { # check DESCRIPTION EXPECTED ACTUAL
    if [ "$2" = "$3" ]; then
        echo "ok    $1"
    else
        printf 'FAIL  %s\n      expected: %s\n      actual:   %s\n' "$1" "$2" "$3"
        fails=$((fails + 1))
    fi
}

for repo in team.git ana luis; do
    [ -d "$repo" ] || { echo "there is no $repo here" >&2; exit 1; }
done
tip() { git -C "$1" rev-parse --verify --quiet "$2"; }

check "the history in team.git" "Start planning
Write the list of guests
Write the menu
Choose the music
Add a waltz
Merge branch 'music'" "$(git -C team.git log --reverse --topo-order --format=%s main)"
check "the menu was rebased, not merged" 1 "$(git -C team.git rev-list --merges --count main)"
check "who wrote each commit" "ana ana luis luis ana luis" \
    "$(git -C team.git log --reverse --topo-order --format=%an main | xargs)"
check "music is deleted on the server" main "$(git -C team.git branch --format='%(refname:short)' | xargs)"
for person in ana luis; do
    check "$person is up to date" "$(tip team.git main)" "$(tip $person main)"
    check "$person's copy of origin has no music" "" "$(tip $person refs/remotes/origin/music)"
    check "$person has nothing pending" "" "$(git -C $person status --porcelain)"
done
check "v1 is an annotated tag in team.git" tag "$(git -C team.git cat-file -t v1 2> /dev/null)"
check "luis has a remote called backup" yes "$(git -C luis remote get-url backup > /dev/null 2>&1 && echo yes)"
check "backup has main" "$(tip team.git main)" "$(git -C luis ls-remote backup refs/heads/main 2> /dev/null | cut -f1)"
check "backup has v1" "$(tip team.git v1)" "$(git -C luis ls-remote backup refs/tags/v1 2> /dev/null | cut -f1)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
