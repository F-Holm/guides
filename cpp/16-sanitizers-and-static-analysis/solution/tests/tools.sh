#!/usr/bin/env bash
# Runs every tool against every program of a tree and prints a matrix.
#   tests/tools.sh <tree>                 e.g. ../starter or .
#   tests/tools.sh <tree> --expect-clean  exit 1 if any tool finds anything
#   tests/tools.sh <tree> --expect FILE   exit 1 unless each "program tool" line of FILE was found
set -u
TREE=$(cd "${1:?usage: tools.sh <tree> [--expect-clean | --expect FILE]}" && pwd)
MODE=${2:-}
EXPECT=${3:-}
export DEBUGINFOD_URLS=   # sanitizer symbolization may otherwise wait for network symbol downloads
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

PROGRAMS=(greet team average podium ready import meter)
DYNAMIC=(address undefined thread libdebug valgrind)
STATIC=(warnings clang-sa clang-tidy cppcheck)

make -s -C "$TREE" clean > /dev/null
for san in "" address undefined thread libdebug; do
    make -s -C "$TREE" SAN="$san" > /dev/null 2>&1 || { echo "build failed: SAN=$san" >&2; exit 2; }
done

run() {   # run <tool> <program>: prints "found" or "-"
    local tool=$1 prog=$2 out=$WORK/out rc
    if [ "$tool" = valgrind ]; then
        local vtool=(--tool=memcheck --leak-check=full)
        [ "$prog" = ready ] && vtool=(--tool=helgrind)            # races: helgrind, not memcheck
        timeout 20 valgrind -q "${vtool[@]}" --error-exitcode=99 "$TREE/build/plain/$prog" > "$out" 2>&1
        rc=$?
        [ $rc -eq 99 ] && echo found || echo -
        return
    fi
    ASAN_OPTIONS=detect_leaks=1 TSAN_OPTIONS=halt_on_error=1 timeout 20 "$TREE/build/$tool/$prog" > "$out" 2>&1
    if grep -qE 'ERROR: (Address|Leak)Sanitizer|runtime error:|WARNING: ThreadSanitizer|Error: attempt to|Assertion .* failed' "$out"; then
        echo found
    else
        echo -
    fi
}

static() {   # static <tool> <program>
    local tool=$1 f=$TREE/src/$2.cpp warn=(-std=c++23 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wnon-virtual-dtor)
    case $tool in
        warnings)   { g++ -O2 "${warn[@]}" -c "$f" -o /dev/null; clang++ "${warn[@]}" -fsyntax-only "$f"; } 2>&1 | grep -q 'warning:' ;;
        clang-sa)   clang++ -std=c++23 --analyze "$f" -o /dev/null 2>&1 | grep -q 'warning:' ;;
        clang-tidy) (cd "$TREE" && clang-tidy --quiet "src/$2.cpp" -- -std=c++23 2>/dev/null) | grep -q 'warning:' ;;
        cppcheck)   cppcheck --language=c++ --std=c++20 --enable=warning,performance,portability --quiet \
                        --check-level=exhaustive "$f" 2>&1 | grep -qE 'error|warning|performance|portability' ;;
    esac && echo found || echo -
}

found_list=()
printf '%-8s' program; printf ' %-10s' "${DYNAMIC[@]}" "${STATIC[@]}"; echo
for prog in "${PROGRAMS[@]}"; do
    printf '%-8s' "$prog"
    for tool in "${DYNAMIC[@]}"; do r=$(run "$tool" "$prog"); printf ' %-10s' "$r"; [ "$r" = found ] && found_list+=("$prog $tool"); done
    for tool in "${STATIC[@]}"; do r=$(static "$tool" "$prog"); printf ' %-10s' "$r"; [ "$r" = found ] && found_list+=("$prog $tool"); done
    echo
done
make -s -C "$TREE" clean > /dev/null

if [ "$MODE" = --expect-clean ]; then
    [ ${#found_list[@]} -eq 0 ] && echo "clean: no tool found anything" || { echo "NOT clean: ${found_list[*]}"; exit 1; }
elif [ "$MODE" = --expect ]; then
    missing=0
    while read -r prog tool; do
        [[ -z "$prog" || "$prog" == \#* ]] && continue
        printf '%s\n' "${found_list[@]}" | grep -qx "$prog $tool" || { echo "MISSING: $tool did not find the bug in $prog"; missing=1; }
    done < "$EXPECT"
    [ $missing -eq 0 ] && echo "every expected finding was reported" || exit 1
fi
