#!/usr/bin/env bash
# check-urls.sh < URLS: checks each URL with curl, eight at the same time. The code is
# 1 if any of them is not well.
set -uo pipefail

check() { # check URL: STATUS MILLISECONDS URL
    local result code status seconds
    # --retry is only for failures that can be temporary: 408, 429, 5xx, timeouts.
    result=$(curl --silent --location --output /dev/null \
        --connect-timeout 2 --max-time 10 --retry 1 \
        --write-out '%{http_code} %{time_total}' -- "$1")
    code=$?
    # With a retry, there is one result for each attempt. The last one counts.
    read -r status seconds <<< "${result##*$'\n'}"
    if ((code != 0)); then
        status="curl:$code"
    fi
    LC_ALL=C awk -v s="$status" -v t="$seconds" -v u="$1" \
        'BEGIN { printf "%-8s %6d ms  %s\n", s, t * 1000, u }'
    [[ $code -eq 0 && $status == 2* ]]
}
export -f check # so that the bash that xargs starts knows it

# shellcheck disable=SC2016      # the inner bash expands $1
grep -vE '^[[:space:]]*(#|$)' |
    tr '\n' '\0' |
    xargs -0 -r -n 1 -P 8 bash -c 'check "$1"' _ |
    sort -k 4
# xargs is the one that knows if any failed: 123.
((PIPESTATUS[2] == 0))
