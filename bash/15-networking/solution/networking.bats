#!/usr/bin/env bats
# Tests the scripts in the folder $DIR, or in this one. They only use 127.0.0.1.
# shellcheck disable=SC2016      # the ` and the $ are text

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
    mkdir -p "www/sub dir"
    echo "<h1>hello</h1>" > www/index.html
    echo "with spaces" > "www/sub dir/a b.txt"
    head -c 100000 /dev/urandom > www/random.bin
    echo secret > secret.txt
    ln -s ../secret.txt www/link.txt
    # A different port for each test.
    port=$((20000 + RANDOM % 10000))
    url=http://127.0.0.1:$port
}

teardown() {
    [ -z "${pid-}" ] || kill "$pid" 2> /dev/null || true
}

serve() {
    "$DIR/server.sh" "$port" www 2> log 3>&- &
    pid=$!
}

# The server has gaps between one connection and the next one. So, insist.
get() {
    local i
    for ((i = 0; i < 100; i++)); do
        run --separate-stderr curl -s --max-time 5 "$@"
        [ "$status" -eq 7 ] || [ "$status" -eq 56 ] || [ "$status" -eq 52 ] || return 0
        sleep 0.05
    done
}

ask() { # ask REQUEST-LINE: to the handler, without network. Only the first line
    printf '%s\r\nHost: x\r\n\r\n' "$1" | "$DIR/handler.sh" www 2> log | sed -n '1s/\r$//p'
}

once() { # once ANSWER: a server for one connection
    # shellcheck disable=SC2059      # the \r and \n are for printf
    printf "$1" | nc -l -N 127.0.0.1 "$port" > request 3>&- &
    pid=$!
    until ss -Hltn "sport = :$port" | grep -q .; do sleep 0.02; done
}

@test "handler: an exact answer" {
    printf 'HTTP/1.0 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: 15\r\nConnection: close\r\n\r\n<h1>hello</h1>\n' > expected
    printf 'GET / HTTP/1.1\r\nHost: x\r\n\r\n' | "$DIR/handler.sh" www 2> log | cmp - expected
}

@test "handler: paths" {
    [ "$(ask 'GET /sub%20dir/a%20b.txt?x=1 HTTP/1.1')" = "HTTP/1.0 200 OK" ]
    [ "$(ask 'GET /nosuch HTTP/1.1')" = "HTTP/1.0 404 Not Found" ]
    [ "$(ask 'GET /sub%20dir/ HTTP/1.1')" = "HTTP/1.0 404 Not Found" ]
}

@test "handler: nothing outside the folder" {
    for path in /../secret.txt /%2e%2e/secret.txt '/sub%20dir/../../secret.txt' /link.txt; do
        [ "$(ask "GET $path HTTP/1.1")" = "HTTP/1.0 404 Not Found" ]
    done
}

@test "handler: the request is never code" {
    ask 'GET /$(touch${IFS}hacked) HTTP/1.1'
    ask 'GET /`touch${IFS}hacked` HTTP/1.1'
    ask 'GET /%24(touch${IFS}hacked) HTTP/1.1'
    [ ! -e hacked ]
}

@test "handler: wrong requests" {
    [ "$(ask 'DELETE / HTTP/1.1')" = "HTTP/1.0 501 Not Implemented" ]
    [ "$(ask 'hello')" = "HTTP/1.0 400 Bad Request" ]
    [ "$(printf 'HEAD / HTTP/1.1\r\n\r\n' | "$DIR/handler.sh" www 2> log | tail -1)" = $'\r' ]
}

@test "server: several requests, and a binary file" {
    serve
    get "$url/"
    [ "$output" = "<h1>hello</h1>" ]
    get -o copy "$url/random.bin"
    cmp copy www/random.bin
    get -o /dev/null -w '%{http_code}' "$url/nosuch"
    [ "$output" = 404 ]
}

@test "server: stops at once, and leaves nothing listening" {
    serve
    get "$url/"
    SECONDS=0
    kill "$pid"
    wait "$pid" || true
    [ "$SECONDS" -le 1 ]
    run -7 curl -s "$url/"
}

@test "server: the port is in use" {
    serve
    get "$url/"
    until ss -Hltn "sport = :$port" | grep -q .; do sleep 0.02; done
    run timeout 2 "$DIR/server.sh" "$port" www
    [ "$status" -eq 1 ]
}

@test "http-get: the request and the body" {
    once 'HTTP/1.1 200 OK\r\nX-Test: 1\r\n\r\na\0b\nno end'
    "$DIR/http-get.sh" "$url/some/path?q=1" > body
    printf 'a\0b\nno end' | cmp - body
    [ "$(sed -n 1p request)" = $'GET /some/path?q=1 HTTP/1.0\r' ]
    grep -qi "^Host: 127.0.0.1:$port" request
    [ "$(tail -1 request)" = $'\r' ]
}

@test "http-get: -i, and another status" {
    once 'HTTP/1.1 404 Not Found\r\nX-Test: 1\r\n\r\nnope\n'
    run "$DIR/http-get.sh" -i "$url"
    [ "$status" -eq 1 ]
    [ "$output" = "HTTP/1.1 404 Not Found
X-Test: 1

nope" ]
}

@test "http-get: no answer, not HTTP, and wrong uses" {
    run "$DIR/http-get.sh" "$url"
    [ "$status" -eq 3 ]
    once 'SSH-2.0-OpenSSH\r\n'
    run "$DIR/http-get.sh" "$url"
    [ "$status" -eq 3 ]
    for wrong in "" https://example.com ftp://x "http://a b/"; do
        run "$DIR/http-get.sh" "$wrong"
        [ "$status" -eq 2 ]
    done
}

@test "wait-for: a port that opens later" {
    (sleep 0.5 && exec nc -l 127.0.0.1 "$port") > /dev/null 3>&- &
    pid=$!
    SECONDS=0
    "$DIR/wait-for.sh" 127.0.0.1 "$port" 5
    [ "$SECONDS" -le 3 ]
}

@test "wait-for: never" {
    run "$DIR/wait-for.sh" 127.0.0.1 "$port" 1
    [ "$status" -eq 1 ]
    run "$DIR/wait-for.sh" 127.0.0.1 '1;ls'
    [ "$status" -eq 2 ]
}

@test "check-urls" {
    here=$BATS_TEST_DIRNAME
    socat "TCP-LISTEN:$port,bind=127.0.0.1,fork,reuseaddr" "EXEC:$here/handler.sh www" 2> log 3>&- &
    pid=$!
    "$here/wait-for.sh" 127.0.0.1 "$port"
    run "$DIR/check-urls.sh" <<< "$url/"
    [ "$status" -eq 0 ]
    run "$DIR/check-urls.sh" <<< "# a comment
$url/nosuch

$url/
http://127.0.0.1:9/"
    [ "$status" -eq 1 ]
    [ "${#lines[@]}" -eq 3 ]
    [[ ${lines[0]} =~ ^200\ +[0-9]+\ ms\ +$url/$ ]]
    [[ ${lines[1]} =~ ^404\ +[0-9]+\ ms\ +$url/nosuch$ ]]
    [[ ${lines[2]} =~ ^curl:7\ +[0-9]+\ ms\ +http://127.0.0.1:9/$ ]]
}
