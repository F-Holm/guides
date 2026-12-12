#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./web)
set -u
cd "${1:-web}" || exit 1
fails=0
check() { # check DESCRIPTION EXPECTED ACTUAL
    if [ "$2" = "$3" ]; then
        echo "ok    $1"
    else
        printf 'FAIL  %s\n      expected: %s\n      actual:   %s\n' "$1" "$2" "$3"
        fails=$((fails + 1))
    fi
}
export GIT_ALLOW_PROTOCOL=file

# Everything is checked in a new clone, as a colleague would get it.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
git clone --quiet --recurse-submodules server/site.git "$tmp/site" 2> "$tmp/errors"
check "a new clone with its submodules works" "" "$(cat "$tmp/errors")"
c="$tmp/site"

check "site is pushed" "$(git -C site rev-parse main)" "$(git -C server/site.git rev-parse main)"
check "site has nothing pending" "" "$(git -C site status --porcelain)"
check "the only submodule is theme" "160000 theme" "$(git -C "$c" ls-tree main | awk '$1 == 160000 {print $1, $4}')"
check ".gitmodules only mentions theme" "submodule.theme.path theme" "$(git config --file "$c/.gitmodules" --get-regexp 'path$')"
check "theme is the version 2, with the correction" "theme, version 2
footer: 1px" "$(cat "$c/theme/theme.css" 2> /dev/null)"
check "the correction is on main, in theme's server" "Version 1
Version 2
Fix the footer" "$(git -C server/theme.git log --reverse --format=%s main)"
check "site points to that commit" "$(git -C server/theme.git rev-parse main)" "$(git -C "$c" rev-parse main:theme)"
check "nothing is left of widgets" "" "$(ls -d site/widgets site/.git/modules/widgets 2> /dev/null; git -C site config --get-regexp '^submodule.widgets')"
check "parser is normal files" "100644" "$(git -C "$c" ls-tree main vendor/parser/ | awk '{print $1}')"
check "parser is the version 2" "parser, version 2" "$(cat "$c/vendor/parser/parser.py" 2> /dev/null)"
check "it came with git subtree, in two steps" 2 "$(git -C "$c" log --format=%b main | grep -c '^git-subtree-split')"
check "the history of parser is not in site" "" "$(git -C "$c" log --format=%s main | grep '^Version')"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
