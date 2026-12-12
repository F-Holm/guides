#!/usr/bin/env bash
# Solves the home folder that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "${1:-home}"
export HOME=$PWD GIT_CONFIG_NOSYSTEM=1
unset XDG_CONFIG_HOME

cp "$here/gitconfig" .gitconfig
cp "$here/gitconfig-work" .gitconfig-work

cd play/game
cp "$here/gitattributes" .gitattributes
git add .gitattributes
git add --renormalize .                     # apply the new rules to the files in the index
git commit --quiet -m "Normalize the line endings"

# The files on the disk still have the old endings. Write them again from the index.
git ls-files -z -- run.sh run.bat notes.txt | xargs -0 rm
git restore .

cp "$here/gitignore" .gitignore
touch uploads/.gitkeep
git rm -r --quiet --cached build            # stop following it, but keep the files
git add .gitignore uploads/.gitkeep
git commit --quiet -m "Ignore what is generated or private"

git ls-files --eol
git status --short --ignored
