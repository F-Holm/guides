#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with shorty>
set -u
B=${1:?usage: cli.sh <build-dir>}
fails=0
out=$("$B/shorty" http://Example.org/a https://x.io:8443 2>&1); status=$?
[ $status -eq 0 ] && [ "$out" = "q0U  http://example.org/a
q0V  https://x.io:8443/" ] && echo "ok   round trip" || { echo "FAIL round trip: $out"; fails=1; }
out=$("$B/shorty" ftp://x http://y.com 2>&1); status=$?
[ $status -eq 1 ] && [ "$out" = "shorty: ftp://x: unsupported scheme 'ftp'
q0U  http://y.com/" ] && echo "ok   bad url" || { echo "FAIL bad url: $out"; fails=1; }
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
