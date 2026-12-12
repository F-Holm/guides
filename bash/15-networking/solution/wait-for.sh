#!/usr/bin/env bash
# wait-for.sh HOST PORT [SECONDS]: waits until something accepts connections there.
# The code is 1 if it does not happen in time (default: 10 seconds).
set -uo pipefail

if [[ $# -lt 2 || ! $2 =~ ^[0-9]+$ || ! ${3-10} =~ ^[0-9]+$ ]]; then
    echo "usage: wait-for.sh HOST PORT [SECONDS]" >&2
    exit 2
fi
host=$1 port=$2 seconds=${3-10}

# timeout, because a firewall that drops the packets would stop us for two minutes.
# It cannot run a function, so the connection is made by another bash. The host and
# the port are arguments, and not part of the code.
connects() {
    # shellcheck disable=SC2016      # the inner bash expands $1 and $2
    timeout 1 bash -c ': <> "/dev/tcp/$1/$2"' _ "$host" "$port" 2> /dev/null
}

SECONDS=0
until connects; do
    if ((SECONDS >= seconds)); then
        echo "wait-for.sh: $host:$port does not answer" >&2
        exit 1
    fi
    sleep 0.1
done
