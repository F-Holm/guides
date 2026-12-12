#!/usr/bin/env bash
# retry.sh TIMES COMMAND...: repeats the command until it succeeds, TIMES times at
# most, and waits a little longer after each failure. DELAY is the first wait.

if (($# < 2)) || [[ ! $1 =~ ^[1-9][0-9]*$ ]]; then
    echo "usage: retry.sh TIMES COMMAND..." >&2
    exit 2
fi
times=$1
shift
delay=${DELAY:-1}

for ((attempt = 1; ; attempt++)); do
    "$@" && exit 0
    status=$? # of the command
    ((attempt == times)) && break
    echo "retry.sh: attempt $attempt failed ($status), waiting $delay s" >&2
    sleep "$delay"
    ((delay *= 2))
done
echo "retry.sh: gave up after $times attempts" >&2
exit "$status"
