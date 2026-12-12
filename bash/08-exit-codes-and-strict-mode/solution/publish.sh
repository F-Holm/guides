#!/usr/bin/env bash
# publish.sh SOURCE DEST: converts the pages SOURCE/*.txt to DEST/*.html.
# If something fails, DEST stays as it was. CONVERT is the command that converts.
set -euo pipefail
shopt -s inherit_errexit nullglob

fail() {
    echo "publish.sh: $1" >&2
    exit "${2:-1}"
}
# For the failures that nobody expected. -E: also inside functions.
set -E
trap 'echo "publish.sh: line $LINENO: failed ($?): $BASH_COMMAND" >&2' ERR

(($# == 2)) || fail "usage: publish.sh SOURCE DEST" 2
src=$1 dest=${2%/}
[[ -d $src ]] || fail "$src: not a folder" 2
[[ -n $dest ]] || fail "the destination is empty" 2
read -ra convert <<< "${CONVERT:-cat}" # a command with its options

pages=("$src"/*.txt)
((${#pages[@]} > 0)) || fail "$src: no pages"

# Everything is prepared in a new folder, next to the final one.
new=$dest.new
rm -rf -- "$new"
mkdir -p -- "$new"

for page in "${pages[@]}"; do
    name=$(basename -- "$page" .txt)
    # With pipefail, a failure of the first command is a failure of the line.
    "${convert[@]}" "$page" | sed 's/^/<p>/' > "$new/$name.html"
done

# 1 means "none", which is fine. 2 is a real error.
todo=$(cat -- "${pages[@]}" | grep -c TODO) || (($? == 1))

# Only now, with everything done, touch the published version.
rm -rf -- "$dest.old"
if [[ -e $dest ]]; then
    mv -- "$dest" "$dest.old"
fi
mv -- "$new" "$dest"
rm -rf -- "$dest.old"

echo "Published ${#pages[@]} pages, with $todo TODO"
