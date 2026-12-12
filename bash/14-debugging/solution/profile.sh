#!/usr/bin/env bash
# profile.sh SCRIPT [ARGUMENT]...: runs the script, and then prints on stderr the
# ten lines where it spent the most time.
set -uo pipefail

script=${1:?usage: profile.sh SCRIPT [ARGUMENT]...}
shift
trace=$(mktemp)
trap 'rm -f "$trace"' EXIT

# set -x writes each command before running it, and PS4 goes in front. With the time
# in PS4, the duration of a command is the difference with the next line. The trace
# goes to descriptor 7, so that it does not mix with the script's own errors.
PS4='+ $EPOCHREALTIME $LINENO ' BASH_XTRACEFD=7 bash -x "$script" "$@" 7> "$trace"
code=$?

# Each subshell adds another +. For x=$(cmd), bash writes first "++ cmd", and then
# "+ x=...", so all the levels count.
LC_ALL=C awk '
    /^\++ [0-9]+[.,][0-9]+ [0-9]+ / {
        sub(",", ".", $2)
        if (line) { time[line] += $2 - last; times[line]++ }
        last = $2; line = $3
    }
    END { for (l in time) printf "%d %.0f %d\n", l, time[l] * 1000, times[l] }
' "$trace" | sort -k2,2nr -k1,1n | sed -n '1,10p' |
    while read -r line ms times; do
        printf '%7d ms %6d x  line %-4d %s\n' "$ms" "$times" "$line" \
            "$(sed -n "${line}{s/^[[:space:]]*//;p}" "$script")"
    done >&2
exit "$code"
