#!/usr/bin/env bash
# slow.sh FILE: how many lines there are for each extension. It is correct, but slow.

declare -A count
while IFS= read -r line; do
    name=$(basename "$line")
    if echo "$name" | grep -q '\.'; then
        extension=$(echo "$name" | sed 's/.*\.//' | tr '[:upper:]' '[:lower:]')
    else
        extension=none
    fi
    count[$extension]=$((${count[$extension]:-0} + 1))
done < "$1"
for extension in "${!count[@]}"; do
    echo "$extension ${count[$extension]}"
done | sort
