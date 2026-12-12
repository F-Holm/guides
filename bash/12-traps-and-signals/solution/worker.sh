#!/usr/bin/env bash
# worker.sh FOLDER: processes the files in FOLDER/queue, as they appear, until it
# is asked to stop. Each one becomes FOLDER/done/NAME, in capitals.
#
#   TERM, INT   finish the current file, and stop
#   HUP         read FOLDER/config again
#
# FOLDER/config is optional, and can set PREFIX and PAUSE (seconds per file).
set -euo pipefail

dir=${1:?usage: worker.sh FOLDER}
mkdir -p "$dir/queue" "$dir/done"

log() { echo "worker.sh: $*" >&2; }

# Only one for each folder. The lock disappears with the process, even with kill -9.
exec 9>> "$dir/lock"
if ! flock -n 9; then
    log "another one is working in $dir"
    exit 1
fi

# From here on, whatever the reason for ending, the temporary folder is deleted.
# It is in the same file system as "done", so that mv is instantaneous.
tmp=$(mktemp -d "$dir/tmp.XXXXXX")
cleanup() {
    local code=$?
    rm -rf "$tmp"
    log "bye ($code)"
}
trap cleanup EXIT

load_config() {
    PREFIX="" PAUSE=0
    # shellcheck source=/dev/null
    if [[ -f $dir/config ]]; then source "$dir/config"; fi
    log "configuration: PREFIX=$PREFIX PAUSE=$PAUSE"
}

# The traps only take note. The loop decides when it is a good moment.
stop=no reload=yes
trap 'stop=yes' TERM INT
trap 'reload=yes' HUP

# A signal does not interrupt a program in the foreground: the trap would wait for
# it to end. But it does interrupt `wait`. The 9>&- is so that sleep does not
# inherit the lock, and keep it after we die.
nap() {
    sleep "$1" 9>&- &
    local pid=$!
    wait "$pid" || true
    kill "$pid" 2> /dev/null || true
}

process() { # process FILE
    local name=${1##*/}
    tr '[:lower:]' '[:upper:]' < "$1" > "$tmp/$name"
    # This must not be interrupted halfway, so it does not use nap.
    sleep "$PAUSE" 9>&-
    mv "$tmp/$name" "$dir/done/$PREFIX$name"
    rm "$1"
    log "done: $name"
}

log "ready ($$)"
while [[ $stop == no ]]; do
    if [[ $reload == yes ]]; then
        reload=no
        load_config
    fi
    found=no
    for file in "$dir"/queue/*; do
        [[ -f $file ]] || continue
        found=yes
        process "$file"
        [[ $stop == no && $reload == no ]] || break
    done
    [[ $found == yes ]] || nap 5
done
log "asked to stop"
