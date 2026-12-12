#!/usr/bin/env bash
# duration.sh SECONDS: prints them as 1h 02m 03s.

# 10# because a number such as 0090 would otherwise be octal, and an error.
total=$((10#${1:?usage: duration.sh SECONDS}))
h=$((total / 3600)) m=$((total % 3600 / 60)) s=$((total % 60))

if ((h > 0)); then
    printf '%dh %02dm %02ds\n' "$h" "$m" "$s"
elif ((m > 0)); then
    printf '%dm %02ds\n' "$m" "$s"
else
    printf '%ds\n' "$s"
fi
