#!/usr/bin/env bash
# access.sh [LOG]: a summary of a web server's log. It reads stdin without a file.
#
# The fields, separated by spaces, as awk sees them:
#   1 address   4 [date   6 "METHOD   7 path   9 status   10 bytes
set -euo pipefail

log=$(mktemp)
trap 'rm -f "$log"' EXIT
cat -- "${1:--}" > "$log" # several programs read it, and stdin can be read only once

# The most common line first; with the same count, in alphabetical order.
ranking() { sort | uniq -c | LC_ALL=C sort -k1,1nr -k2; }

echo "Requests: $(wc -l < "$log"), from $(cut -d' ' -f1 "$log" | sort -u | wc -l) addresses"

# One pass, and an associative array. "-" counts as 0 when it is added.
awk '{bytes += $10} END {printf "Sent: %.1f MiB\n", bytes / 1024 / 1024}' "$log"

echo "Status:"
awk '{print $9}' "$log" | sort | uniq -c | awk '{printf "  %s %d\n", $2, $1}'

echo "Top pages:"
awk '{sub(/\?.*/, "", $7); print $7}' "$log" | ranking | sed -n '1,3p' |
    awk '{printf "  %-16s %d\n", $2, $1}'

# [12/Dec/2026:08:00:40 : the second field, separated by colons.
busiest=$(cut -d: -f2 "$log" | ranking | sed -n 1p)
read -r count hour <<< "$busiest"
echo "Busiest hour: $hour:00 ($count)"

echo "Suspicious:"
awk '$6 == "\"POST" && $7 == "/login" && $9 == 401 {failed[$1]++}
     END {for (a in failed) if (failed[a] >= 3) print failed[a], a}' "$log" |
    LC_ALL=C sort -k1,1nr -k2 | awk '{printf "  %s (%d failed logins)\n", $2, $1}'
