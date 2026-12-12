#!/usr/bin/env bash
# dirdiff.sh A B: compares two folders, with their subfolders. A line for each
# difference: "- only in A", "+ only in B", "! different contents".

if [[ $# -ne 2 || ! -d $1 || ! -d $2 ]]; then
    echo "usage: dirdiff.sh FOLDER FOLDER" >&2
    exit 2
fi

names() { (cd "$1" && find . -type f | sed 's|^\./||' | LC_ALL=C sort); }

# comm compares two sorted files, and prints three columns: only in the first, only
# in the second, and in both. Each <( ) is a "file" with the output of a command.
differences=$(
    comm -23 <(names "$1") <(names "$2") | sed 's/^/- /'
    comm -13 <(names "$1") <(names "$2") | sed 's/^/+ /'
    while IFS= read -r file; do
        cmp -s "$1/$file" "$2/$file" || echo "! $file"
    done < <(comm -12 <(names "$1") <(names "$2"))
)
[[ -z $differences ]] && exit 0
LC_ALL=C sort -k2 <<< "$differences"
exit 1
