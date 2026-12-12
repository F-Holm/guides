#!/usr/bin/env bash
# Solves the repositories that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
export GIT_ALLOW_PROTOCOL=file
cd "${1:-web}/site"

# 1. The folders of the submodules are empty until this.
git submodule update --init

# 2. A submodule is a repository. Choose the version there, and record it here.
git -C theme switch --quiet --detach v2
git add theme
git commit --quiet -m "Update the theme to v2"

# 3. Change the submodule: on a branch, because HEAD is detached.
git -C theme config user.name "Ana"             # the configuration is not shared
git -C theme config user.email "ana@example.com"
git -C theme switch main
echo "footer: 1px" >> theme/theme.css
git -C theme commit --quiet -am "Fix the footer"
git add theme
git commit --quiet -m "Use the theme with the new footer"
# First the theme, and then the site that needs it. on-demand does both, in that order.
git push --recurse-submodules=on-demand

# 4. Delete a submodule: the entry, its files, its configuration, and its repository.
git submodule deinit widgets
git rm --quiet widgets
rm -rf .git/modules/widgets
git commit --quiet -m "Remove the widgets"

# 5. The parser as files of our own, without its history.
git subtree add --prefix=vendor/parser ../server/parser.git v1 --squash
git subtree pull --prefix=vendor/parser ../server/parser.git v2 --squash -m "Update the parser to v2"

git push
git log --graph --oneline
