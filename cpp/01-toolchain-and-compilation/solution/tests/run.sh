#!/usr/bin/env bash
# Usage: tests/run.sh <directory with convert, c_client and features>
set -u
B=${1:?usage: run.sh <build-dir>}
fails=0
check() {  # check <description> <expected> <command...>
    local desc=$1 want=$2; shift 2
    local got; got=$("$@" 2>&1)
    if [ "$got" = "$want" ]; then echo "ok   $desc"; else echo "FAIL $desc: expected '$want', got '$got'"; fails=$((fails + 1)); fi
}
status() {  # status <description> <expected exit status> <command...>
    local desc=$1 want=$2; shift 2
    "$@" >/dev/null 2>&1; local got=$?
    if [ "$got" -eq "$want" ]; then echo "ok   $desc"; else echo "FAIL $desc: exit $got, expected $want"; fails=$((fails + 1)); fi
}

check "km to mi"          "62.1371 mi"  "$B/convert" 100 km mi
check "ft to m"           "3.048 m"     "$B/convert" 10 ft m
check "m to m"            "1.5 m"       "$B/convert" 1.5 m m
check "C to F (via C)"    "212 F"       "$B/convert" 100 C F
check "F to C"            "-40 C"       "$B/convert" -40 F C
check "C to K"            "273.15 K"    "$B/convert" 0 C K
check "C program calls C++" "42.195 km = 26.219 mi" "$B/c_client"
check "unknown unit"      "convert: unknown unit: parsec" "$B/convert" 1 parsec m
check "length to temperature" "convert: cannot convert km to C" "$B/convert" 1 km C
check "not a number"      "convert: not a number: 12abc" "$B/convert" 12abc m km
status "usage error"      1 "$B/convert" 1 m
status "success"          0 "$B/convert" 1 m ft
"$B/features" | grep -q '^__cplusplus = 202[3-9]' && echo "ok   built as C++23 or later" \
    || { echo "FAIL features: $("$B/features" | grep __cplusplus)"; fails=$((fails + 1)); }

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
