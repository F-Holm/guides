#!/usr/bin/env bash
# Downloads the pinned standalone Asio release into third_party/ for the
# Makefile build, verifying its SHA-256 first. (CMake gets it with FetchContent.)
# Asio is header-only: nothing is compiled here.
#   scripts/fetch-asio.sh [dir]
set -euo pipefail
dir=${1:-third_party}
version=1-39-0
sha256=cc27087fad4b6d85c6b8e4c896c57144b417cfc5a5eab9e204565f51adaec1de
file=asio-$version.tar.gz
mkdir -p "$dir"
cd "$dir"
if [ ! -f "$file" ]; then
    curl -sSfL -o "$file.part" "https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-$version.tar.gz"
    mv "$file.part" "$file"
fi
echo "$sha256  $file" | sha256sum --check --quiet || { echo "fetch-asio.sh: checksum mismatch" >&2; rm -f "$file"; exit 1; }
tar xzf "$file"
ln -sfn "asio-asio-$version/asio" asio     # the headers are in asio/include
echo "fetch-asio.sh: Asio $version in $dir/asio/include"
