#!/usr/bin/env bash
# disk-alert.sh [-l LIMIT] URL: sends a message to URL for each file system that is
# LIMIT % full or more (default: 90).
#
# - The message is a POST of the text "HOST: PATH is at N%".
# - Each file system is reported once a day at most. $STATE_DIR (default:
#   ~/.local/state/disk-alert) has a file for each day, with the paths reported.
# - If the message cannot be sent, it tries 3 times, waiting 1 and 2 seconds. If it is
#   not sent in the end, it is not noted as reported.
# - Exit code: 0 if all is well or everything was reported; 1 if a message could not be
#   sent; 2 for a wrong use.
set -euo pipefail

limit=90
while getopts :l: option; do
    case $option in
        l) limit=$OPTARG ;;
        *)
            echo "usage: disk-alert.sh [-l LIMIT] URL" >&2
            exit 2
            ;;
    esac
done
shift $((OPTIND - 1))
if (($# != 1)) || [[ ! $limit =~ ^[0-9]{1,3}$ ]]; then
    echo "usage: disk-alert.sh [-l LIMIT] URL" >&2
    exit 2
fi
url=$1

state_dir=${STATE_DIR:-$HOME/.local/state/disk-alert}
mkdir -p "$state_dir"
reported=$state_dir/$(date +%F)
touch "$reported"

send() { # send TEXT
    local attempt
    for attempt in 1 2 3; do
        if curl -fsS --max-time 10 --data-raw "$1" -- "$url" > /dev/null; then
            return 0
        fi
        ((attempt == 3)) || sleep "$attempt"
    done
    return 1
}

code=0
host=$(hostname)
disks=$(df --output=pcent,target)
while read -r percent path; do
    percent=${percent%\%}
    [[ $percent =~ ^[0-9]+$ ]] || continue # the header, or a "-"
    ((percent >= limit)) || continue
    if grep -qxF -- "$path" "$reported"; then continue; fi
    if send "$host: $path is at $percent%"; then
        printf '%s\n' "$path" >> "$reported"
    else
        echo "disk-alert.sh: could not report $path" >&2
        code=1
    fi
done <<< "$disks"
exit "$code"
