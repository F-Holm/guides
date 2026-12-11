#!/usr/bin/env bash
# Usage: tests/http_test.sh path/to/httpd
set -u
BIN=${1:?usage: http_test.sh path/to/httpd}
PORT=${PORT:-8619}
HERE=$(cd "$(dirname "$0")" && pwd)
URL=http://127.0.0.1:$PORT
fails=0

"$BIN" -p "$PORT" -t 4 "$HERE/www" 2>/dev/null &
SERVER=$!
trap 'kill $SERVER 2>/dev/null' EXIT
sleep 0.3

check() {   # check <description> <expected> <actual>
    if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi
}
code()   { curl -s -o /dev/null -w '%{http_code}' "$@"; }
header() { curl -s -D - -o /dev/null "${@:2}" | tr -d '\r' | grep -i "^$1:" | cut -d' ' -f2-; }
raw()    { printf "$1" | nc -q 1 127.0.0.1 "$PORT" | head -n 1 | tr -d '\r'; }

check "GET /"                          200 "$(code $URL/)"
check "index body"                     "<h1>It works!</h1>" "$(curl -s $URL/ | grep h1)"
check "percent-decoding"               "hello world" "$(curl -s "$URL/hello%20world.txt")"
check "Content-Type html"              "text/html; charset=utf-8" "$(header Content-Type $URL/)"
check "Content-Type css"               "text/css; charset=utf-8" "$(header Content-Type $URL/style.css)"
check "Content-Type json"              "application/json" "$(header Content-Type $URL/data.json)"
check "Content-Length"                 "12" "$(header Content-Length "$URL/hello%20world.txt")"
check "HEAD has headers"               "12" "$(header Content-Length -I "$URL/hello%20world.txt")"
check "HEAD has no body"               "0" "$(curl -s -I "$URL/hello%20world.txt" -o /dev/null -w '%{size_download}')"
check "404"                            404 "$(code $URL/nope.html)"
check "directory redirect"             301 "$(code $URL/sub)"
check "redirect Location"              "/sub/" "$(header Location $URL/sub)"
check "directory index"                200 "$(code $URL/sub/)"
check "directory without index"        404 "$(code $URL/emptydir/)"
check "traversal ../"                  403 "$(code --path-as-is $URL/../../etc/passwd)"
check "traversal %2e%2e"               403 "$(code --path-as-is "$URL/%2e%2e/%2e%2e/etc/passwd")"
check "NUL byte"                       400 "$(code "$URL/index.html%00.txt")"
check "bad escape"                     400 "$(code "$URL/%zz")"
check "query string ignored"           200 "$(code "$URL/index.html?x=1")"
check "POST -> 405"                    405 "$(code -X POST $URL/)"
check "405 Allow header"               "GET, HEAD" "$(header Allow -X DELETE $URL/)"
check "body -> 413"                    413 "$(code -X GET --data-binary hello $URL/)"
check "HTTP/1.1 without Host"          "HTTP/1.1 400 Bad Request" "$(raw 'GET / HTTP/1.1\r\n\r\n')"
check "HTTP/1.0 without Host"          "HTTP/1.1 200 OK" "$(raw 'GET / HTTP/1.0\r\n\r\n')"
check "unsupported version"            "HTTP/1.1 505 HTTP Version Not Supported" "$(raw 'GET / HTTP/2.0\r\nHost: x\r\n\r\n')"
check "garbage request line"           "HTTP/1.1 400 Bad Request" "$(raw 'HELLO\r\n\r\n')"
check "huge headers -> 431"            "HTTP/1.1 431 Request Header Fields Too Large" \
      "$(raw "GET / HTTP/1.1\r\nHost: x\r\nX: $(head -c 9000 /dev/zero | tr '\0' a)\r\n\r\n")"
check "keep-alive reuses connection"   "1" "$(curl -sv $URL/ $URL/style.css 2>&1 -o /dev/null | grep -ci 're-using\|reusing')"
check "Connection: close honored"      "close" "$(header Connection -H 'Connection: close' $URL/)"
check "pipelined requests"             "2" "$(printf 'GET / HTTP/1.1\r\nHost: x\r\n\r\nGET /style.css HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n' \
                                              | nc -q 2 127.0.0.1 $PORT | grep -c '^HTTP/1.1 200')"

mkdir -p "$HERE/www/tmp" && ln -sf /etc/passwd "$HERE/www/tmp/escape"
check "symlink escaping root"          403 "$(code $URL/tmp/escape)"
rm -rf "$HERE/www/tmp"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
