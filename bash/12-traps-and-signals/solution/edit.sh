#!/usr/bin/env bash
# edit.sh FILE COMMAND...: replaces the file with the output of the command, which
# receives the file on stdin. If anything fails, or you press Ctrl-C, the file does
# not change.
set -euo pipefail

(($# >= 2)) || {
    echo "usage: edit.sh FILE COMMAND..." >&2
    exit 2
}
file=$1
shift

# Next to the file: in another file system, mv would be a copy, and not atomic.
new=$(mktemp "$file.XXXXXX")
trap 'rm -f "$new"' EXIT

"$@" < "$file" > "$new"
chmod --reference="$file" "$new" # mktemp creates it only for the owner
mv "$new" "$file"
