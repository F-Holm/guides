#!/usr/bin/env bats
# Tests the four files, from the folder in $DIR, or from this one.

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    data=$BATS_TEST_DIRNAME/../starter
    cd "$BATS_TEST_TMPDIR" || return
}

@test "invoice" {
    run --separate-stderr "$DIR/invoice.sh" "$data/invoice.txt"
    [ -z "$stderr" ]
    [ "$output" = "2 pencil .............. 3.00
08 eraser .............. 7.92
1 big notebook ........ 12.05
10 clip ................ 0.50
Total: 23.47" ]
}

@test "slow: the same result, ten times faster" {
    for ((i = 0; i < 300; i++)); do
        echo "dir.$((i % 7))/a b$i.${i: -1}"
        echo "dir.d/README"
        echo "x/photo.JPG"
    done > list
    ms() { echo $((${EPOCHREALTIME/[.,]/} / 1000)); }
    t0=$(ms)
    bash "$data/slow.sh" list > expected
    t1=$(ms)
    bash "$DIR/slow.sh" list > actual
    t2=$(ms)
    diff expected actual
    echo "before: $((t1 - t0)) ms, after: $((t2 - t1)) ms"
    ((10 * (t2 - t1) < t1 - t0))
}

@test "trace: the chain of calls" {
    cat > s.sh << 'END'
set -euo pipefail
source "$1/trace.bash"
inner() {
    grep -q nosuch /etc/passwd
}
outer() { inner "$@"; }

echo start
outer 1 2
echo never
END
    run --separate-stderr bash s.sh "$DIR"
    [ "$status" -eq 1 ]
    [ "$output" = start ]
    [ "$stderr" = "s.sh: failed (1): grep -q nosuch /etc/passwd
    at inner (s.sh:4)
    at outer (s.sh:6)
    at main (s.sh:9)" ]
}

@test "trace: nothing to say if everything goes well" {
    cat > s.sh << 'END'
set -euo pipefail
source "$1/trace.bash"
if grep -q nosuch /etc/passwd; then echo no; fi
false || true
echo end
END
    run bash s.sh "$DIR"
    [ "$status" -eq 0 ]
    [ "$output" = end ]
}

@test "profile: the slowest line is the first" {
    cat > s.sh << 'END'
echo "args: $*"
for i in 1 2 3; do
    sleep 0.1
done
x=$(sleep 0.05)
echo error >&2
exit 4
END
    run --separate-stderr "$DIR/profile.sh" s.sh "a b"
    [ "$status" -eq 4 ]
    [ "$output" = "args: a b" ]
    [ "${stderr_lines[0]}" = error ]
    [[ ${stderr_lines[1]} =~ ^\ +3[0-9][0-9]\ ms\ +3\ x\ \ line\ 3\ +sleep\ 0.1$ ]]
    [[ ${stderr_lines[2]} =~ ^\ +[5-9][0-9]\ ms\ +[0-9]+\ x\ \ line\ 5\ +x= ]]
}
