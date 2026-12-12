#!/usr/bin/env bash
# rename.sh FILE...: prints a new name for each picture, without running any program.
# PREFIX changes the start of the names.

prefix=${PREFIX:-photo}
n=0

for path in "$@"; do
    name=${path##*/}      # after the last /
    dir=${path%"$name"}   # what is left when the name is removed: "" or "a/b/"
    extension=${name##*.} # after the last dot

    # Without a dot, nothing is removed, and the "extension" is the whole name.
    if [[ $extension == "$name" || $name == .* ]]; then
        echo "rename.sh: $path: no extension" >&2
        continue
    fi
    extension=${extension,,}
    extension=${extension/#jpeg/jpg} # /# only at the start

    ((n += 1))
    printf '%s -> %s%s-%03d.%s\n' "$path" "$dir" "$prefix" "$n" "$extension"
done
