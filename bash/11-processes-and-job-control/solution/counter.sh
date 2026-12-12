#!/usr/bin/env bash
# counter.sh FILE: adds one to the number in the file, and prints it. Many can run at
# the same time.
set -euo pipefail
file=${1:?usage: counter.sh FILE}

exec 9>> "$file.lock" # the lock is on another file, which nobody deletes
flock 9               # waits until nobody else has it. It is released at the end

n=0
[[ ! -s $file ]] || n=$(< "$file")
n=$((n + 1))
echo "$n" > "$file.new"
mv "$file.new" "$file"
echo "$n"
