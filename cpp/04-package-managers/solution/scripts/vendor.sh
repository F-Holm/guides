#!/usr/bin/env bash
# Vendoring: download the pinned dependency sources into third_party/, verifying
# each archive against its SHA-256 before extracting it. (third_party/ is ignored
# by git here; some projects commit it instead, see theory.md.)
#   scripts/vendor.sh [dir]
set -euo pipefail
dir=${1:-third_party}
mkdir -p "$dir"
cd "$dir"

fetch() {  # fetch <url> <file> <sha256>
    if [ ! -f "$2" ]; then
        curl -sSfL -o "$2.part" "$1"
        mv "$2.part" "$2"
    fi
    echo "$3  $2" | sha256sum --check --quiet || { echo "vendor.sh: checksum mismatch for $2" >&2; rm -f "$2"; exit 1; }
    tar xf "$2"
}

fetch https://github.com/fmtlib/fmt/archive/refs/tags/12.2.1.tar.gz fmt-12.2.1.tar.gz \
      449374d74f31b67796dece454d59b93e6f1538efcce0e9ac78000c98142c139e
fetch https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz json-3.12.0.tar.xz \
      42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
fetch https://github.com/CLIUtils/CLI11/archive/refs/tags/v2.7.2.tar.gz CLI11-2.7.2.tar.gz \
      46eef3101da70852ec7af026e09d485ccee81813331c8c6052d39344443b83da
touch .stamp
echo "vendor.sh: fmt 12.2.1, nlohmann/json 3.12.0, CLI11 2.7.2 in $dir/"
