#!/usr/bin/env bash
# Creates four repositories and a clone of one of them: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-web}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }
mkdir -p "$dir/server"
cd "$dir"
export GIT_ALLOW_PROTOCOL=file                  # submodules from a local folder
export GIT_AUTHOR_NAME=Ana GIT_AUTHOR_EMAIL=ana@example.com
export GIT_COMMITTER_NAME=Ana GIT_COMMITTER_EMAIL=ana@example.com

publish() { # publish NAME FILE: a bare repository with two versions of one file
    git init --quiet --initial-branch=main "tmp-$1"
    for version in 1 2; do
        echo "$1, version $version" > "tmp-$1/$2"
        git -C "tmp-$1" add .
        git -C "tmp-$1" commit --quiet -m "Version $version"
        git -C "tmp-$1" tag "v$version"
    done
    git clone --quiet --bare "tmp-$1" "server/$1.git"
    rm -rf "tmp-$1"
}
publish theme theme.css
publish widgets widgets.js
publish parser parser.py

# The site uses the first version of theme and widgets, as submodules.
git init --quiet --bare --initial-branch=main server/site.git
git clone --quiet server/site.git tmp-site 2> /dev/null
cd tmp-site
echo "<h1>Hello</h1>" > index.html
git add .
for name in theme widgets; do
    git submodule --quiet add "../$name.git" "$name"
    git -C "$name" switch --quiet --detach v1
done
git add .
git commit --quiet -m "Start the site"
git push --quiet
cd ..
rm -rf tmp-site

# Somebody who does not know that there are submodules.
git clone --quiet server/site.git site
git -C site config user.name "Ana"
git -C site config user.email "ana@example.com"
echo "Created $dir."
