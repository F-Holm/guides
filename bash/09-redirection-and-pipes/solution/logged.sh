#!/usr/bin/env bash
# logged.sh LOG COMMAND...: runs the command as if nothing happened, and also
# writes its output to LOG, with [out] or [err] before each line.
set -o pipefail

if (($# < 2)); then
    echo "usage: logged.sh LOG COMMAND..." >&2
    exit 2
fi
log=$1
shift
: > "$log" || exit 2

# Copies stdin to stdout, and to the log with a label.
copy() {
    local line
    while IFS= read -r line || [[ -n $line ]]; do
        printf '%s\n' "$line"
        printf '[%s] %s\n' "$1" "$line" >> "$log"
    done
}

# A pipe only takes stdout, and here both outputs need their own. 3 is a copy of
# the outer pipe. Inside, 2>&1 sends the errors to the inner pipe, and then >&3
# sends the normal output to the outer one. The order matters.
#
#   command ─┬─ stderr ──▶ copy err ──▶ stderr
#            └─ stdout ──▶ 3 ─────────▶ copy out ──▶ stdout
#
# With pipefail, the exit code of the command comes through both pipes.
{ "$@" 2>&1 >&3 3>&- | copy err >&2; } 3>&1 | copy out
