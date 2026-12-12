#!/usr/bin/env bash
# slow.sh FILE: how many lines there are for each extension.
#
# The original started seven processes for each line. This one starts none.

declare -A count
while IFS= read -r line; do
    name=${line##*/}
    if [[ $name == *.* ]]; then
        extension=${name##*.}
        extension=${extension,,}
    else
        extension=none
    fi
    ((count[$extension] += 1))
done < "$1"
for extension in "${!count[@]}"; do
    echo "$extension ${count[$extension]}"
done | sort
