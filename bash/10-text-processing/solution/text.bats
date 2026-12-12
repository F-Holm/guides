#!/usr/bin/env bats
# Tests the three scripts, from the folder in $DIR, or from this one.

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    data=$BATS_TEST_DIRNAME/../starter
    cd "$BATS_TEST_TMPDIR" || return
}

summary="Requests: 253, from 7 addresses
Sent: 6.2 MiB
Status:
  200 172
  304 41
  401 12
  404 17
  500 11
Top pages:
  /products        94
  /                56
  /img/logo.png    20
Busiest hour: 08:00 (65)
Suspicious:
  198.51.100.66 (7 failed logins)
  203.0.113.7 (3 failed logins)"

@test "access: the summary" {
    run "$DIR/access.sh" "$data/access-log.txt"
    [ "$status" -eq 0 ]
    [ "$output" = "$summary" ]
}

@test "access: from stdin" {
    run "$DIR/access.sh" < "$data/access-log.txt"
    [ "$output" = "$summary" ]
}

@test "access: only three pages, and ties in alphabetical order" {
    for page in /d /c /b /a; do
        echo "1.1.1.1 - - [12/Dec/2026:23:00:00 +0000] \"GET $page HTTP/1.1\" 200 - \"-\" \"x\""
    done > log
    run "$DIR/access.sh" log
    [ "$status" -eq 0 ]
    [ "$(sed -n '/Top/,/Busiest/p' <<< "$output" | awk '{print $1}' | xargs)" = "Top /a /b /c Busiest" ]
    [ "${lines[1]}" = "Sent: 0.0 MiB" ]
}

@test "orders" {
    run "$DIR/orders.sh" "$data/orders.json"
    [ "$status" -eq 0 ]
    [ "$output" = '"id","customer","city","units","total"
1001,"Ana Gómez","Rosario",3,110.99
1003,"Zoe","Lima",0,0
1004,"Ana Gómez","Rosario",3,59.97
"","","","",170.96' ]
}

@test "orders: quotes, commas, and a city that is missing" {
    jq '.orders[1].paid = true | .orders |= [.[1]]' "$data/orders.json" > o.json
    run "$DIR/orders.sh" o.json
    [ "${lines[1]}" = '1002,"Luis ""Lucho"" Paz","?",1,210' ]
}

@test "orders: a file that is not JSON" {
    echo "{" > bad.json
    run "$DIR/orders.sh" bad.json
    [ "$status" -ne 0 ]
}

@test "set-option: change, activate and add" {
    printf 'a = 1\n#  port=80\n  host=x\nport_max = 5' > conf
    "$DIR/set-option.sh" conf port 8080
    "$DIR/set-option.sh" conf host y
    "$DIR/set-option.sh" conf new "two words"
    [ "$(cat conf)" = "a = 1
port = 8080
host = y
port_max = 5
new = two words" ]
}

@test "set-option: an active line is preferred to a comment" {
    printf '# port = 80\nport = 90\nport = 91\n' > conf
    "$DIR/set-option.sh" conf port 1
    [ "$(cat conf)" = "# port = 80
port = 1
port = 91" ]
}

@test "set-option: characters that are special for sed" {
    printf 'axb = 0\na.b = 1\n' > conf
    # shellcheck disable=SC1003,SC2016      # the $ and the \ are text
    for value in '/usr/bin' 'a&b' 'x|y' 'C:\new' '$1 \1' '\'; do
        "$DIR/set-option.sh" conf a.b "$value"
        [ "$(cat conf)" = "axb = 0
a.b = $value" ]
    done
}

@test "set-option: a wrong key" {
    echo "a = 1" > conf
    run "$DIR/set-option.sh" conf ".*|d;" 2
    [ "$status" -eq 2 ]
    [ "$(cat conf)" = "a = 1" ]
}
