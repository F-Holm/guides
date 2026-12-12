#!/usr/bin/env bash
# server.sh PORT FOLDER: serves the files of the folder on http://127.0.0.1:PORT.
# One request at a time: it is for learning, and not for the Internet.
set -uo pipefail

if [[ ! ${1-} =~ ^[0-9]+$ || ! -d ${2-} ]]; then
    echo "usage: server.sh PORT FOLDER" >&2
    exit 2
fi
port=$1 root=$2

# nc would not complain: it opens the port with SO_REUSEPORT, so two can share it, and
# each connection goes to one or the other.
if (: <> "/dev/tcp/127.0.0.1/$port") 2> /dev/null; then
    echo "server.sh: port $port is in use" >&2
    exit 1
fi
here=$(dirname -- "${BASH_SOURCE[0]}")

tmp=$(mktemp -d)
mkfifo "$tmp/request" "$tmp/answer"
pids=()
cleanup() {
    kill "${pids[@]}" 2> /dev/null
    rm -rf "$tmp"
}
trap cleanup EXIT
trap 'exit 0' TERM INT

echo "http://127.0.0.1:$port" >&2
while true; do
    # A circle: nc writes the request in a pipe, and reads the answer from another.
    # A normal pipeline has only one direction, so they are named pipes.
    # -N closes the connection when the answer ends.
    nc -l -N 127.0.0.1 "$port" < "$tmp/answer" > "$tmp/request" &
    pids=($!)
    # Opening a named pipe waits for the other end, and redirections go from left to
    # right. Both open "answer" first. In a different order, they wait forever.
    "$here/handler.sh" "$root" > "$tmp/answer" < "$tmp/request" &
    pids+=($!)
    # In the background, and with wait, so that the trap acts at once.
    if ! wait "${pids[0]}"; then
        echo "server.sh: cannot listen on port $port" >&2
        exit 1
    fi
    wait "${pids[1]}"
done
