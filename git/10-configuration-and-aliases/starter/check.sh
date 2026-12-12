#!/usr/bin/env bash
# Checks your configuration: starter/check.sh [DIR]   (default: ./home)
set -u
cd "${1:-home}" || exit 1
export HOME=$PWD GIT_CONFIG_NOSYSTEM=1
unset XDG_CONFIG_HOME
fails=0
check() { # check DESCRIPTION EXPECTED ACTUAL
    if [ "$2" = "$3" ]; then
        echo "ok    $1"
    else
        printf 'FAIL  %s\n      expected: %s\n      actual:   %s\n' "$1" "$2" "$3"
        fails=$((fails + 1))
    fi
}

echo "# configuration"
game=play/game
check "the identity in play/" "Ana <ana@home.example>" \
    "$(git -C "$game" config user.name) <$(git -C "$game" config user.email)>"
check "the identity in work/" "Ana <ana@work.example>" \
    "$(git -C work/api config user.name) <$(git -C work/api config user.email)>"
check "nothing is configured in the repositories" "" \
    "$(for r in $game work/api; do git -C "$r" config --local --get-regexp '^(user|alias)\.'; done)"
check "new repositories use main" main "$(git config init.defaultBranch)"
check "pull only moves forward" only "$(git config pull.ff)"
check "conflicts show the base" zdiff3 "$(git config merge.conflictStyle)"

echo "# the project"
cd $game || exit 1
eol() { git ls-files --eol -- "$1" | awk '{print $1, $2}'; }
check "the endings of notes.txt are LF in the repository" i/lf "$(eol notes.txt | cut -d' ' -f1)"
check "run.sh is LF everywhere" "i/lf w/lf" "$(eol run.sh)"
check "run.bat is LF in the repository, and CRLF in the files" "i/lf w/crlf" "$(eol run.bat)"
check "logo.png did not change" "$(git rev-parse "$(git rev-list --max-parents=0 main):logo.png")" \
    "$(git rev-parse HEAD:logo.png)"
check "...and it is binary" "logo.png: binary: set" "$(git check-attr binary logo.png)"
check "the files in the repository" ".gitattributes .gitignore logo.png notes.txt readme.txt run.bat run.sh uploads/.gitkeep" \
    "$(git ls-files | LC_ALL=C sort | xargs)"
check "the others are still on the disk" "yes" \
    "$([ -f build/game.bin ] && [ -f .env ] && [ -f debug.log ] && [ -f uploads/photo.jpg ] && echo yes)"
touch important.log other.log
check "important.log is not ignored, but other.log is" "other.log" "$(git check-ignore important.log other.log)"
rm -f important.log other.log
check "nothing is pending" "" "$(git status --porcelain)"

echo "# aliases"
check "git last" "$(git log -1 --format=%h)" "$(git last 2> /dev/null | grep -o "$(git log -1 --format=%h)" | head -1)"
echo change >> readme.txt; git add readme.txt
git unstage readme.txt > /dev/null 2>&1
check "git unstage FILE" " M readme.txt" "$(git status --porcelain)"
git restore readme.txt
(cd uploads && git cleanup > /dev/null 2>&1)
check "git cleanup deletes only the merged branches" "main pending" "$(git branch --format='%(refname:short)' | xargs)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
