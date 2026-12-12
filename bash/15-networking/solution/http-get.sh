#!/usr/bin/env bash
# http-get.sh [-i] URL: a small HTTP client, without curl. It writes the body on
# stdout; with -i, the status and the headers too. The code is 0 for 2xx, 1 for
# another status, 2 for a wrong use and 3 if there is no valid answer.
set -uo pipefail

show_headers=no
if [[ ${1-} == -i ]]; then
    show_headers=yes
    shift
fi
if [[ ! ${1-} =~ ^http://([A-Za-z0-9.-]+)(:([0-9]+))?(/[^[:space:]#]*)?$ ]]; then
    echo "usage: http-get.sh [-i] http://HOST[:PORT][/PATH]" >&2
    exit 2
fi
host=${BASH_REMATCH[1]}
port=${BASH_REMATCH[3]:-80}
path=${BASH_REMATCH[4]:-/}

fail() {
    echo "http-get.sh: $1" >&2
    exit 3
}

# Descriptor 3 is the connection, for reading and for writing.
{ exec 3<> "/dev/tcp/$host/$port"; } 2> /dev/null || fail "cannot connect to $host:$port"

# With HTTP/1.0, the server sends the body as it is, without chunks, and closes the
# connection at the end. Lines end with \r\n, and an empty one ends the request.
printf '%s\r\n' "GET $path HTTP/1.0" "Host: $host:$port" "User-Agent: http-get.sh" "" >&3

IFS= read -r -t 10 status_line <&3 || fail "no answer"
status_line=${status_line%$'\r'}
[[ $status_line =~ ^HTTP/1\.[01]\ ([0-9]{3}) ]] || fail "this is not HTTP: ${status_line@Q}"
status=${BASH_REMATCH[1]}

[[ $show_headers == no ]] || echo "$status_line"
while IFS= read -r -t 10 header <&3; do
    header=${header%$'\r'}
    [[ $show_headers == no ]] || echo "$header"
    [[ -n $header ]] || break
done

# The body can be binary, so it must not pass through a variable.
cat <&3
[[ $status == 2* ]]
