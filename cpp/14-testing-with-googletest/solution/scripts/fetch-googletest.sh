#!/usr/bin/env bash
# Downloads the pinned GoogleTest release into third_party/ for the Makefile
# build, verifying its SHA-256 first. (CMake gets it with FetchContent.)
#   scripts/fetch-googletest.sh [dir]
set -euo pipefail
dir=${1:-third_party}
version=1.17.0
sha256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
file=googletest-$version.tar.gz
mkdir -p "$dir"
cd "$dir"
if [ ! -f "$file" ]; then
    curl -sSfL -o "$file.part" "https://github.com/google/googletest/releases/download/v$version/$file"
    mv "$file.part" "$file"
fi
echo "$sha256  $file" | sha256sum --check --quiet || { echo "fetch-googletest.sh: checksum mismatch" >&2; rm -f "$file"; exit 1; }
tar xzf "$file"
ln -sfn "googletest-$version" googletest
echo "fetch-googletest.sh: GoogleTest $version in $dir/googletest"
