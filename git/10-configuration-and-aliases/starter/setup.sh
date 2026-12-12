#!/usr/bin/env bash
# Creates a home folder to practise in: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-home}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }
mkdir -p "$dir"
cd "$dir"
export HOME=$PWD GIT_CONFIG_NOSYSTEM=1
unset XDG_CONFIG_HOME
export GIT_AUTHOR_NAME=Ana GIT_AUTHOR_EMAIL=old@example.com
export GIT_COMMITTER_NAME=Ana GIT_COMMITTER_EMAIL=old@example.com

git init --quiet --initial-branch=main work/api
git init --quiet --initial-branch=main play/game
cd play/game

# A project without .gitattributes or .gitignore, edited on every system.
printf 'one\r\ntwo\r\n' > notes.txt                       # CRLF
printf 'one\ntwo\n' > readme.txt
printf '#!/bin/sh\r\necho hi\r\n' > run.sh                # CRLF: cannot run on Linux
printf '@echo off\r\necho hi\r\n' > run.bat
printf '\211PNG\r\n\032\n\0\r\n\r\n' > logo.png           # these bytes must not change
mkdir build
echo "compiled" > build/game.bin
git -c core.autocrlf=false add .
git commit --quiet -m "Import the project"
git branch merged-1
git branch merged-2
git switch --quiet -c pending
git commit --quiet --allow-empty -m "Something new"
git switch --quiet main

# Not committed, and they should not be.
echo "PASSWORD=1234" > .env
echo "noise" > debug.log
mkdir uploads
echo "a photo" > uploads/photo.jpg

echo "Created $dir."
