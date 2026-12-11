#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with dupfind>
set -u
B=$(cd "${1:?usage: cli.sh <build-dir>}" && pwd)
fails=0
ok() { echo "ok   $1"; }
ko() { echo "FAIL $1"; fails=$((fails + 1)); }
T=$(mktemp -d)
trap 'chmod -R u+rwx "$T"; rm -rf "$T"' EXIT
cd "$T"
mkdir -p photos/2025 backup
printf 'jpeg data' >photos/img1.jpg
cp photos/img1.jpg photos/2025/img1-copy.jpg
cp photos/img1.jpg backup/img1.jpg
head -c 3000 /dev/zero >photos/blank.raw
cp photos/blank.raw backup/blank.raw
printf 'other data' >notes.txt

out=$("$B/dupfind" .); status=$?
[ $status -eq 1 ] && [ "$out" = "2 x 2.9 KiB:
  ./backup/blank.raw
  ./photos/blank.raw
3 x 9 B:
  ./backup/img1.jpg
  ./photos/2025/img1-copy.jpg
  ./photos/img1.jpg
6 files, 2 duplicate groups, 2.9 KiB reclaimable" ] && ok "duplicates" || ko "duplicates ($status): $out"
out=$("$B/dupfind" -m 100 .); status=$?
[ $status -eq 1 ] && [ "$out" = "2 x 2.9 KiB:
  ./backup/blank.raw
  ./photos/blank.raw
2 files, 1 duplicate groups, 2.9 KiB reclaimable" ] && ok "-m filters" || ko "-m: $out"
out=$("$B/dupfind" photos/2025 notes.txt 2>&1); status=$?
[ $status -eq 0 ] && [ "$out" = "dupfind: notes.txt: Not a directory
1 files, 0 duplicate groups, 0 B reclaimable" ] && ok "no duplicates, bad root" || ko "no duplicates: $out"
"$B/dupfind" 2>/dev/null; [ $? -eq 2 ] && ok "usage" || ko "usage"
if [ "$(id -u)" -ne 0 ]; then
    chmod 000 photos/2025
    err=$("$B/dupfind" . 2>&1 >/dev/null)
    [ -z "$err" ] && ok "unreadable directory skipped" || ko "unreadable directory: $err"
    chmod 755 photos/2025
fi
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
