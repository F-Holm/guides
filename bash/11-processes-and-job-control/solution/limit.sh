#!/usr/bin/env bash
# limit.sh SECONDS COMMAND...: runs the command, and kills it if it takes too long.
# It asks first (TERM), and one second later, it insists (KILL). The exit code is
# that of the command, or 124 if it had to be stopped.

if [[ ! ${1-} =~ ^[0-9]+(\.[0-9]+)?$ ]] || (($# < 2)); then
    echo "usage: limit.sh SECONDS COMMAND..." >&2
    exit 2
fi
seconds=$1
shift

# In the background, stdin would be /dev/null. <&0 keeps the one of the script.
"$@" <&0 &
command=$!

# The guard is a subshell. exec replaces it with sleep, so that it is one process,
# and killing it leaves nothing behind.
(exec sleep "$seconds") > /dev/null 2>&1 &
guard=$!

# The first one that ends says what happened.
wait -n -p first "$command" "$guard"
code=$?
if [[ $first == "$command" ]]; then
    kill "$guard" 2> /dev/null
    exit "$code"
fi

kill -TERM "$command" 2> /dev/null
for ((i = 0; i < 10; i++)); do
    kill -0 "$command" 2> /dev/null || exit 124 # -0 only asks if it exists
    sleep 0.1
done
kill -KILL "$command" 2> /dev/null
exit 124
