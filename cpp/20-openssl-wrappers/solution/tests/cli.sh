#!/usr/bin/env bash
# End-to-end tests for cryptool, checked against coreutils and the openssl CLI.
#   tests/cli.sh <build-dir>
set -u
B=$(cd "${1:?usage: cli.sh <build-dir>}" && pwd)   # absolute: the tests run in a temporary directory
T="$B/cryptool"
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
cd "$W"
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

: > empty
printf 'hello\n' > small
head -c 1000000 /dev/urandom > big     # several 64 KiB chunks

# ---- hash and hmac ------------------------------------------------------------
check "SHA256 = sha256sum"      "$(sha256sum empty small big)" "$("$T" hash empty small big)"
check "SHA512 = sha512sum"      "$(sha512sum big)" "$("$T" hash -a SHA512 big)"
check "BLAKE2b512 = b2sum"      "$(b2sum small)" "$("$T" hash -a BLAKE2b512 small)"
out=$("$T" hash missing small 2>&1); rc=$?
check "missing file"            $'cryptool: missing: cannot open\n'"$(sha256sum small)" "$out"
check "missing file exit code"  1 "$rc"
check "unknown algorithm"       "cryptool: unknown digest algorithm" "$("$T" hash -a NOPE small 2>&1 | head -1)"

head -c 32 /dev/urandom > key
check "HMAC = openssl dgst"     "$(openssl dgst -sha256 -mac HMAC -macopt hexkey:"$(xxd -p -c 256 key)" big | sed 's/.*= //')" \
                                "$("$T" hmac -k key big)"

# ---- encrypt and decrypt ------------------------------------------------------
printf 'correct horse battery staple\n' > pass
printf 'wrong\n' > wrong
for f in empty small big; do
    "$T" encrypt -p pass -i 1000 "$f" "$f.ctl" && "$T" decrypt -p pass "$f.ctl" "$f.out"
    check "round trip: $f" "$(sha256sum < "$f")" "$(sha256sum < "$f.out")"
done
check "size: header + data + tag" $((36 + 6 + 16)) "$(stat -c %s small.ctl)"
check "magic"                   "CTL1" "$(head -c 4 small.ctl)"
check "iterations in the header" "000003e8" "$(xxd -p -s 4 -l 4 small.ctl)"
"$T" encrypt -p pass small default.ctl          # default: 600000 iterations
check "default iterations"      "000927c0" "$(xxd -p -s 4 -l 4 default.ctl)"
"$T" encrypt -p pass -i 1000 small again.ctl
[ "$(xxd -p -s 8 -l 28 small.ctl)" != "$(xxd -p -s 8 -l 28 again.ctl)" ] && echo "ok   fresh salt and nonce" || { echo "FAIL salt/nonce reused"; fails=$((fails + 1)); }

out=$("$T" decrypt -p wrong small.ctl result 2>&1); rc=$?
check "wrong password"          "cryptool: small.ctl: wrong password, or the file was modified" "$out"
check "wrong password: exit 1"  1 "$rc"
check "no output left behind"   "" "$(ls | grep -E '^result|partial')"

# Flip one bit in each region: iterations, salt, nonce, ciphertext, tag.
for offset in 7 12 30 40 $(( $(stat -c %s small.ctl) - 1 )); do
    cp small.ctl tampered
    byte=$(xxd -p -s "$offset" -l 1 tampered)
    printf "$(printf '\\x%02x' $(( 0x$byte ^ 1 )))" | dd of=tampered bs=1 seek="$offset" conv=notrunc status=none
    "$T" decrypt -p pass tampered result 2>/dev/null
    check "bit flipped at byte $offset" "1 none" "$? $( [ -e result ] && echo exists || echo none)"
done
head -c 50 big.ctl > truncated
check "truncated"               1 "$("$T" decrypt -p pass truncated result 2>/dev/null; echo $?)"
check "not a cryptool file"     "cryptool: small: not a cryptool file" "$("$T" decrypt -p pass small result 2>&1)"

# ---- Ed25519, against the openssl CLI ----------------------------------------
"$T" keygen sk.pem pk.pem > keygen.out
check "private key mode 600"    600 "$(stat -c %a sk.pem)"
check "openssl derives the same public key" "$(cat pk.pem)" "$(openssl pkey -in sk.pem -pubout)"
check "keygen prints the raw key" "public key $(openssl pkey -in sk.pem -pubout -outform DER | tail -c 32 | xxd -p -c 64)" "$(cat keygen.out)"

"$T" sign sk.pem big big.sig
check "signature size"          64 "$(stat -c %s big.sig)"
check "openssl verifies ours"   "Signature Verified Successfully" \
      "$(openssl pkeyutl -verify -pubin -inkey pk.pem -rawin -in big -sigfile big.sig)"
openssl pkeyutl -sign -inkey sk.pem -rawin -in big -out openssl.sig
check "deterministic: same bytes as openssl" "$(xxd -p big.sig)" "$(xxd -p openssl.sig)"
check "verify"                  "signature OK" "$("$T" verify pk.pem big big.sig)"
cp big big.modified; printf x >> big.modified
out=$("$T" verify pk.pem big.modified big.sig); rc=$?
check "modified file"           "signature INVALID 1" "$out $rc"

openssl genpkey -algorithm ed25519 -aes-256-cbc -pass pass:secret -out encrypted.pem 2>/dev/null
check "encrypted key: no prompt" 1 "$(timeout 5 "$T" sign encrypted.pem small s.sig < /dev/null > /dev/null 2>&1; echo $?)"
openssl genpkey -algorithm rsa -pkeyopt rsa_keygen_bits:2048 -out rsa.pem 2>/dev/null
check "RSA refused"             "cryptool: not an Ed25519 key" "$("$T" sign rsa.pem small s.sig 2>&1)"

check "usage"                   2 "$("$T" frobnicate > /dev/null 2>&1; echo $?)"
check "missing -p"              2 "$("$T" encrypt small x > /dev/null 2>&1; echo $?)"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
