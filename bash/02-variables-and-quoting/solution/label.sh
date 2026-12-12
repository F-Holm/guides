#!/usr/bin/env bash
# label.sh DEST TITLE FILE...: copies the files to the folder DEST, with the
# title before their names, and writes an index.

dest=$1 # no spaces. An assignment is never split, so it does not need quotes
title=$2
shift 2 # now $1 is the first file, and "$@" all of them

mkdir -p -- "$dest"
for file in "$@"; do # "$@": each argument is one word, as it came
    name=$(basename -- "$file")
    cp -- "$file" "$dest/${title}_$name" # {} because title_ would be another name
done

names=$(ls "$dest") # before creating the index
printf '%s\n' "$title" "$names" > "$dest/index.txt"

echo "$title: $# files"                        # double quotes: variables are replaced
echo "It's done. The price is \$5 for each." # except if the $ is escaped
