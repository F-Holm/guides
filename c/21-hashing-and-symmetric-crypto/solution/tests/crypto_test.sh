#!/usr/bin/env bash
# Usage: tests/crypto_test.sh path/to/vault
set -u
VAULT=$(realpath "${1:?usage: crypto_test.sh path/to/vault}")
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

printf 'hello\n' > small.txt
: > empty.bin
head -c 300000 /dev/urandom > big.bin        # several 64 KiB chunks
head -c 32 /dev/urandom > key.bin

# --- interoperability with standard tools ---
check "sha256 == sha256sum"   "$(sha256sum big.bin)" "$("$VAULT" hash big.bin)"
check "sha256 of empty file"  "$(sha256sum empty.bin)" "$("$VAULT" hash empty.bin)"
hexkey=$(xxd -p -c 256 key.bin)
want=$(openssl dgst -sha256 -mac HMAC -macopt hexkey:"$hexkey" big.bin | awk '{print $NF}')
got=$("$VAULT" hmac key.bin big.bin | cut -d' ' -f1)
check "hmac == openssl dgst"  "$want" "$got"
check "verify ok"             "OK" "$("$VAULT" verify key.bin big.bin "$got")"
check "verify mismatch"       "MISMATCH" "$("$VAULT" verify key.bin small.txt "$got")"
want=$(openssl kdf -keylen 32 -kdfopt digest:SHA256 -kdfopt pass:secret \
       -kdfopt hexsalt:00112233445566778899aabbccddeeff -kdfopt iter:1000 PBKDF2 | tr -d ':' | tr 'A-F' 'a-f')
check "pbkdf2 == openssl kdf" "$want" "$("$VAULT" kdf secret 00112233445566778899aabbccddeeff 1000)"

# --- encryption round trips ---
export VAULT_PASSWORD='correct horse battery staple'
for f in empty.bin small.txt big.bin; do
    "$VAULT" encrypt "$f" "$f.vlt" && "$VAULT" decrypt "$f.vlt" "$f.out"
    check "round trip $f" "same" "$(cmp -s "$f" "$f.out" && echo same)"
done
check "ciphertext size = plaintext + 52" "$(( $(stat -c %s big.bin) + 52 ))" "$(stat -c %s big.bin.vlt)"
"$VAULT" encrypt small.txt again.vlt
check "fresh salt+nonce each time" "different" "$(cmp -s small.txt.vlt again.vlt || echo different)"

# --- failures must not release plaintext ---
VAULT_PASSWORD=wrong "$VAULT" decrypt big.bin.vlt wrong.out 2>/dev/null
check "wrong password rejected" "no output" "$([ -e wrong.out ] || [ -e wrong.out.tmp ] || echo no output)"

flip() {   # flip <file> <offset> <out>
    cp "$1" "$3"
    printf "$(printf '\\x%02x' $(( $(od -An -tu1 -j "$2" -N1 "$1") ^ 1 )))" |
        dd of="$3" bs=1 seek="$2" conv=notrunc status=none
}
size=$(stat -c %s big.bin.vlt)
for spot in "header:9" "ciphertext:5000" "last-ct-byte:$((size - 17))" "tag:$((size - 1))"; do
    name=${spot%%:*}; off=${spot##*:}
    flip big.bin.vlt "$off" tampered.vlt
    "$VAULT" decrypt tampered.vlt tampered.out 2>/dev/null; rc=$?
    check "flipped bit in $name rejected" "1 none" "$rc $([ -e tampered.out ] || [ -e tampered.out.tmp ] || echo none)"
done
head -c 40 big.bin.vlt > short.vlt
"$VAULT" decrypt short.vlt short.out 2>/dev/null
check "truncated file rejected" "1" "$?"
printf 'VLT1\xff\xff\xff\xff' > evil.vlt; head -c 60 /dev/zero >> evil.vlt
check "absurd iteration count rejected" "unreasonable" "$("$VAULT" decrypt evil.vlt evil.out 2>&1 | grep -o unreasonable)"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
