#!/usr/bin/env bash
# Integration tests: the semver program as a user runs it. Prints TAP.
# Usage: tests/cli_test.sh path/to/semver
set -u
BIN=${1:?usage: cli_test.sh path/to/semver}
n=0 failed=0
echo "TAP version 13"
check() {   # check <description> <expected> <actual>
    n=$((n + 1))
    if [ "$2" = "$3" ]; then echo "ok $n - $1"; else
        echo "not ok $n - $1"; echo "    # expected: $(printf '%q' "$2")"; echo "    #      got: $(printf '%q' "$3")"
        failed=$((failed + 1))
    fi
}

check "sort by precedence" \
      "$(printf '1.0.0-alpha\n1.0.0-alpha.1\n1.0.0-beta.2\n1.0.0-beta.11\n1.0.0-rc.1\n1.0.0\n1.2.0\n1.10.0')" \
      "$(printf '1.10.0\n1.0.0\n1.0.0-rc.1\n1.2.0\n1.0.0-beta.11\n1.0.0-alpha\n1.0.0-beta.2\n1.0.0-alpha.1\n' | "$BIN" sort)"
check "sort skips blank lines"        "$(printf '0.1.0\n0.2.0')" "$(printf '0.2.0\n\n0.1.0\n' | "$BIN" sort)"
check "sort of nothing"               "" "$("$BIN" sort < /dev/null)"
check "sort reports bad lines"        "semver: line 2: invalid version: 1.2" "$(printf '1.0.0\n1.2\n' | "$BIN" sort 2>&1 >/dev/null)"
check "sort fails on bad lines"       "1" "$(printf '1.0.0\nx\n' | "$BIN" sort > /dev/null 2>&1; echo $?)"
check "sort keeps the good lines"     "1.0.0" "$(printf '1.0.0\nx\n' | "$BIN" sort 2>/dev/null)"
check "cmp less"                      "<" "$("$BIN" cmp 1.0.0-rc.1 1.0.0)"
check "cmp equal (build ignored)"     "=" "$("$BIN" cmp 1.0.0+a 1.0.0+b)"
check "cmp greater"                   ">" "$("$BIN" cmp 1.10.0 1.9.9)"
check "cmp invalid"                   "semver: 1.0: syntax error" "$("$BIN" cmp 1.0 1.0.0 2>&1)"
check "bump minor"                    "1.3.0" "$("$BIN" bump minor 1.2.3-rc.1+b)"
check "bump overflow"                 "1" "$("$BIN" bump major 18446744073709551615.0.0 > /dev/null 2>&1; echo $?)"
check "usage"                         "1" "$("$BIN" > /dev/null 2>&1; echo $?)"

echo "1..$n"
[ "$failed" -eq 0 ]
