#!/usr/bin/env bash
# Test PKI for the chat (exercise 23's script, plus client certificates).
#   ca.pem/.key           the CA everyone trusts
#   server.pem/.key       CN=localhost, SAN localhost + 127.0.0.1, serverAuth
#   alice, bob            client certificates (clientAuth) signed by ca
#   mallory               a client certificate signed by other-ca (must be rejected)
#   "bad nick"            signed by ca, but its CN is not a valid nick
# Usage: tests/gen-certs.sh <dir>
set -euo pipefail
dir=${1:?usage: gen-certs.sh <dir>}
mkdir -p "$dir"
cd "$dir"
umask 077                                  # private keys: rw-------
newkey=(-newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes)

for ca in ca other-ca; do
    openssl req -x509 "${newkey[@]}" -keyout "$ca.key" -out "$ca.pem" -days 30 \
        -subj "/CN=Guides Test CA ($ca)" \
        -addext "basicConstraints=critical,CA:TRUE" \
        -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
done

issue() {   # issue <file-name> <CN> <signing CA> <extensions...>
    local name=$1 cn=$2 ca=$3; shift 3
    openssl req -new "${newkey[@]}" -keyout "$name.key" -out "$name.csr" -subj "/CN=$cn" 2>/dev/null
    printf '%s\n' "basicConstraints=CA:FALSE" "keyUsage=critical,digitalSignature" "$@" > "$name.ext"
    openssl x509 -req -in "$name.csr" -CA "$ca.pem" -CAkey "$ca.key" -out "$name.pem" -days 7 \
        -extfile "$name.ext" 2>/dev/null
    rm -f "$name.csr" "$name.ext"
}

issue server   localhost ca       "extendedKeyUsage=serverAuth" "subjectAltName=DNS:localhost,IP:127.0.0.1"
issue alice    alice     ca       "extendedKeyUsage=clientAuth"
issue bob      bob       ca       "extendedKeyUsage=clientAuth"
issue mallory  mallory   other-ca "extendedKeyUsage=clientAuth"
issue badnick  "eve smith" ca     "extendedKeyUsage=clientAuth"

chmod 644 ./*.pem
openssl verify -CAfile ca.pem server.pem alice.pem bob.pem
