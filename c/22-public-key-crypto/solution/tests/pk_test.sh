#!/usr/bin/env bash
# Interoperability and tampering tests.  Usage: tests/pk_test.sh path/to/pk
set -u
PK=$(realpath "${1:?usage: pk_test.sh path/to/pk}")
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

head -c 100000 /dev/urandom > data.bin
: > empty.bin

# --- keys ---
"$PK" keygen ed25519 alice.key alice.pub > /dev/null
check "private key mode 600"       "600" "$(stat -c %a alice.key)"
check "openssl reads pk's key"     "ED25519 Private-Key:" "$(openssl pkey -in alice.key -text -noout | head -1 | tr -s ' ')"
openssl genpkey -algorithm ed25519 -out carol.key 2>/dev/null
openssl pkey -in carol.key -pubout -out carol.pub
check "fingerprint of openssl key" "0" "$("$PK" fingerprint carol.pub > /dev/null; echo $?)"
want=$(openssl pkey -pubin -in carol.pub -outform DER | tail -c 32 | sha256sum | cut -c1-8)
check "fingerprint = sha256(raw)"  "$want" "$("$PK" fingerprint carol.pub | cut -c1-8)"

# --- signatures, both directions ---
"$PK" sign alice.key data.bin data.sig
check "signature is 64 bytes"      "64" "$(stat -c %s data.sig)"
check "pk verifies pk"             "signature OK" "$("$PK" verify alice.pub data.bin data.sig)"
check "openssl verifies pk"        "Signature Verified Successfully" \
      "$(openssl pkeyutl -verify -rawin -pubin -inkey alice.pub -in data.bin -sigfile data.sig)"
openssl pkeyutl -sign -rawin -inkey carol.key -in data.bin -out carol.sig
check "pk verifies openssl"        "signature OK" "$("$PK" verify carol.pub data.bin carol.sig)"
"$PK" sign alice.key empty.bin empty.sig
check "empty file signature"       "signature OK" "$("$PK" verify alice.pub empty.bin empty.sig)"

cp data.bin changed.bin; printf 'X' | dd of=changed.bin bs=1 seek=500 conv=notrunc status=none
check "modified file rejected"     "signature INVALID" "$("$PK" verify alice.pub changed.bin data.sig)"
cp data.sig bad.sig; printf '\x00' | dd of=bad.sig bs=1 seek=10 conv=notrunc status=none
check "modified signature rejected" "signature INVALID" "$("$PK" verify alice.pub data.bin bad.sig)"
check "wrong public key rejected"  "signature INVALID" "$("$PK" verify carol.pub data.bin data.sig)"

# --- sealing ---
"$PK" keygen x25519 bob.key bob.pub > /dev/null
"$PK" keygen x25519 eve.key eve.pub > /dev/null
for f in empty.bin data.bin; do
    "$PK" seal bob.pub "$f" "$f.pks" && "$PK" open bob.key "$f.pks" "$f.out"
    check "seal/open $f" "same" "$(cmp -s "$f" "$f.out" && echo same)"
done
check "sealed size = n + 64"       "$((100000 + 64))" "$(stat -c %s data.bin.pks)"
"$PK" open eve.key data.bin.pks eve.out 2>/dev/null
check "wrong private key rejected" "1 none" "$? $([ -e eve.out ] || [ -e eve.out.tmp ] || echo none)"
size=$(stat -c %s data.bin.pks)
for off in 5 40 1000 $((size - 1)); do
    cp data.bin.pks t.pks
    printf '\xff' | dd of=t.pks bs=1 seek="$off" conv=notrunc status=none
    "$PK" open bob.key t.pks t.out 2>/dev/null
    check "tampered byte $off rejected" "1 none" "$? $([ -e t.out ] || [ -e t.out.tmp ] || echo none)"
done

# --- wrong key types ---
"$PK" sign bob.key data.bin x.sig 2>/dev/null;  check "x25519 key cannot sign" "1" "$?"
"$PK" seal alice.pub data.bin x.pks 2>/dev/null; check "ed25519 key cannot seal" "1" "$?"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
