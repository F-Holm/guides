#!/usr/bin/env bash
# totp.sh [TIME]: the code of six digits of two-factor authentication (RFC 6238) for
# the key in base32 that arrives on stdin.
set -euo pipefail

now=${1:-$EPOCHSECONDS}
[[ $now =~ ^[0-9]+$ ]] || {
    echo "usage: totp.sh [TIME] < KEY" >&2
    exit 2
}

IFS= read -r secret || [[ -n ${secret-} ]]
secret=${secret//[[:space:]-]/}
secret=${secret^^}
# base32 needs groups of 8 letters, and the keys are usually written without the =.
while ((${#secret} % 8 != 0)); do secret+="="; done
key=$(base32 -d <<< "$secret" 2> /dev/null | od -An -v -tx1 | tr -d ' \n') || key=""
[[ -n $key ]] || {
    echo "totp.sh: the key is not valid base32" >&2
    exit 1
}

# HMAC-SHA1 of the number of periods of 30 seconds, as 8 bytes.
printf -v counter '%016x' $((now / 30))
# shellcheck disable=SC2001      # a \x before each pair of digits
bytes=$(sed 's/../\\x&/g' <<< "$counter")
mac=$(printf '%b' "$bytes" | openssl dgst -sha1 -mac HMAC -macopt "hexkey:$key")
mac=${mac##* }

# The last digit says where to read 4 bytes. Their first bit is ignored.
offset=$((16#${mac: -1}))
number=$((16#${mac:offset*2:8} & 0x7fffffff))
printf '%06d\n' $((number % 1000000))
