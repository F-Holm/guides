#!/usr/bin/env bash
# words.sh [-n N] [-x WORD]... [FILE...]: the most frequent words, the most common first.

limit=10
declare -A skip=() count=()
files=()

while (($# > 0)); do
    case $1 in
        -n)
            limit=${2-}
            shift
            ;;
        -x)
            [[ -n ${2-} ]] && skip[${2,,}]=1
            shift
            ;;
        *) files+=("$1") ;;
    esac
    shift
done
if [[ ! $limit =~ ^[1-9][0-9]*$ ]]; then
    echo "usage: words.sh [-n N] [-x WORD]... [FILE...]" >&2
    exit 2
fi

# With no files, "${files[@]}" is no argument at all, and cat reads stdin.
while IFS= read -r line || [[ -n $line ]]; do
    line=${line,,}
    # What is not a letter, a digit or an apostrophe becomes a space. Then, read
    # splits at the spaces, without expanding any glob.
    read -ra words <<< "${line//[^[:alnum:]\']/ }"
    for word in "${words[@]}"; do
        [[ -v skip[$word] ]] || ((count[$word] += 1))
    done
done < <(cat -- "${files[@]}")

# An associative array has no order: sort lines of "COUNT WORD".
mapfile -t sorted < <(
    for word in "${!count[@]}"; do
        printf '%d %s\n' "${count[$word]}" "$word"
    done | LC_ALL=C sort -k1,1nr -k2,2
)
for line in "${sorted[@]:0:limit}"; do
    printf '%5d %s\n' "${line%% *}" "${line#* }"
done
