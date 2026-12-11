#!/usr/bin/env bash
# End-to-end tests for httpd, with curl and raw requests over bash's /dev/tcp.
#   tests/cli.sh <build-dir>
set -u
B=${1:?usage: cli.sh <build-dir>}
HERE=$(cd "$(dirname "$0")/.." && pwd)
WORK=$(mktemp -d)
SERVER_PID=
cleanup() { [ -n "$SERVER_PID" ] && kill "$SERVER_PID" 2>/dev/null; rm -rf "$WORK"; }
trap cleanup EXIT
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

# A copy of the sample site, plus a 5 MiB binary file and a symlink out of the root.
cp -r "$HERE/www" "$WORK/www"
head -c 5242880 /dev/urandom > "$WORK/www/big.bin"
echo secret > "$WORK/secret.txt"
ln -s ../secret.txt "$WORK/www/escape"

"$B/httpd" -H 127.0.0.1 -p 0 -r "$WORK/www" -t 1 -j 2 > "$WORK/out" 2> "$WORK/err" &
SERVER_PID=$!
for _ in $(seq 50); do grep -q '^serving' "$WORK/out" && break; sleep 0.1; done
PORT=$(sed -n 's/^serving .* on 127\.0\.0\.1:\([0-9]*\)$/\1/p' "$WORK/out")
[ -n "$PORT" ] || { echo "FAIL: the server did not start"; cat "$WORK/err"; exit 1; }
U=http://127.0.0.1:$PORT

code() { curl -sS -o /dev/null -w '%{http_code}' "$@"; }
header() { curl -sS -D - -o /dev/null "${@:2}" | tr -d '\r' | sed -n "s/^$1: //Ip"; }

check "index"             "$(cat "$WORK/www/index.html")" "$(curl -sS "$U/")"
check "content type"      "text/html; charset=utf-8" "$(header Content-Type "$U/")"
check "content length"    "$(stat -c %s "$WORK/www/index.html")" "$(header Content-Length "$U/")"
check "css type"          "text/css; charset=utf-8" "$(header Content-Type "$U/style.css")"
check "HEAD: no body"     "0" "$(curl -sS -I -o /dev/null -w '%{size_download}' "$U/")"
check "HEAD: same length" "$(header Content-Length "$U/")" "$(header Content-Length -I "$U/")"
check "encoded name"      "A file whose name has spaces." "$(curl -sS "$U/docs/notes%20and%20links.txt")"
check "directory 301"     "301 $U/docs/" "$(curl -sS -o /dev/null -w '%{http_code} %{redirect_url}' "$U/docs")"
check "directory index"   200 "$(code "$U/docs/")"
check "not found"         404 "$(code "$U/nope.html")"
check "dot-dot"           404 "$(code --path-as-is "$U/../secret.txt")"
check "encoded dot-dot"   404 "$(code --path-as-is "$U/%2e%2e/secret.txt")"
check "symlink escape"    404 "$(code "$U/escape")"
check "big file"          "$(sha256sum < "$WORK/www/big.bin")" "$(curl -sS "$U/big.bin" | sha256sum)"

etag=$(header ETag "$U/style.css")
check "304"               304 "$(code -H "If-None-Match: $etag" "$U/style.css")"
check "etag changes"      200 "$(touch -d '2020-01-01' "$WORK/www/style.css"; code -H "If-None-Match: $etag" "$U/style.css")"

check "405"               "405 GET, HEAD" "$(curl -sS -o /dev/null -X DELETE -w '%{http_code} ' "$U/" ; header Allow -X DELETE "$U/")"
check "echo"              "hello body" "$(curl -sS --data-binary 'hello body' "$U/api/echo")"
check "echo type"         "text/x-test" "$(header Content-Type --data-binary x -H 'Content-Type: text/x-test' "$U/api/echo")"
head -c 2000000 /dev/zero > "$WORK/large"
check "413"               413 "$(code --data-binary @"$WORK/large" "$U/api/echo")"

before=$(curl -sS "$U/api/stats" | sed 's/.*"connections": \([0-9]*\).*/\1/')
curl -sS -o /dev/null -o /dev/null -o /dev/null "$U/" "$U/style.css" "$U/docs/"
after=$(curl -sS "$U/api/stats" | sed 's/.*"connections": \([0-9]*\).*/\1/')
check "keep-alive: 3 requests, 1 connection" 2 "$((after - before))"   # that one, and the stats request

# Raw requests: what curl would never send.
raw() { exec 3<>"/dev/tcp/127.0.0.1/$PORT"; printf "$1" >&3; timeout 3 cat <&3 | tr -d '\r'; exec 3<&-; }
check "400 no Host"       "HTTP/1.1 400 Bad Request" "$(raw 'GET / HTTP/1.1\r\n\r\n' | head -1)"
check "400 closes"        "Connection: close" "$(raw 'GET / HTTP/1.1\r\n\r\n' | grep '^Connection')"
check "505"               "HTTP/1.1 505 HTTP Version Not Supported" "$(raw 'GET / HTTP/3.0\r\nHost: x\r\n\r\n' | head -1)"
check "501 chunked"       "HTTP/1.1 501 Not Implemented" "$(raw 'POST /api/echo HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n' | head -1)"
check "431"               "HTTP/1.1 431 Request Header Fields Too Large" "$(raw "GET / HTTP/1.1\r\nHost: x\r\nX-Big: $(head -c 20000 /dev/zero | tr '\0' a)\r\n\r\n" | head -1)"
start=$(date +%s%N)
out=$(raw 'GET /style.css HTTP/1.0\r\n\r\n')
ms=$(( ($(date +%s%N) - start) / 1000000 ))   # well under raw's 3 s timeout: the server closed
check "HTTP/1.0"          $'HTTP/1.1 200 OK\nConnection: close' "$(echo "$out" | grep -E '^(HTTP/|Connection:)')"
[ "$ms" -lt 1500 ] && echo "ok   HTTP/1.0 closes after the response" || { echo "FAIL HTTP/1.0 still open after ${ms} ms"; fails=$((fails + 1)); }
check "pipelining"        $'HTTP/1.1 200 OK\nHTTP/1.1 404 Not Found\nHTTP/1.1 200 OK' \
      "$(raw 'GET /style.css HTTP/1.1\r\nHost: x\r\n\r\nGET /nope HTTP/1.1\r\nHost: x\r\n\r\nGET / HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n' | grep '^HTTP/')"

exec 3<>"/dev/tcp/127.0.0.1/$PORT"
start=$(date +%s%N); cat <&3 > /dev/null; ms=$(( ($(date +%s%N) - start) / 1000000 )); exec 3<&-
[ "$ms" -ge 800 ] && [ "$ms" -lt 3000 ] && echo "ok   idle timeout after ${ms} ms" || { echo "FAIL idle timeout after ${ms} ms"; fails=$((fails + 1)); }

grep -q '"GET /style.css HTTP/1.1" 304$' "$WORK/err" && echo "ok   access log" || { echo "FAIL access log"; fails=$((fails + 1)); }
check "not a directory"   "httpd: /nonexistent: not a directory" "$("$B/httpd" -r /nonexistent 2>&1)"

kill -TERM "$SERVER_PID"; wait "$SERVER_PID"; rc=$?; SERVER_PID=
check "SIGTERM exit code" 0 "$rc"
grep -q '^httpd: stopped after [0-9]* connection(s), [0-9]* request(s)$' "$WORK/err" && echo "ok   shutdown log" || { echo "FAIL shutdown log"; fails=$((fails + 1)); }

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
