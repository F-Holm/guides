#!/usr/bin/env bash
# Creates a private test CA, a server certificate it signs, and an unrelated CA.
# Usage: tests/gen-certs.sh <dir>
set -euo pipefail
dir=${1:?usage: gen-certs.sh <dir>}
mkdir -p "$dir"
cd "$dir"
umask 077                                  # private keys: rw------- (certificates are public)
newkey=(-newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes)

for ca in ca other-ca; do
    openssl req -x509 "${newkey[@]}" -keyout "$ca.key" -out "$ca.pem" -days 30 \
        -subj "/CN=Guides Test CA ($ca)" \
        -addext "basicConstraints=critical,CA:TRUE" \
        -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
done

openssl req -new "${newkey[@]}" -keyout server.key -out server.csr -subj "/CN=localhost" 2>/dev/null
cat > server.ext <<'EXT'
basicConstraints=CA:FALSE
keyUsage=critical,digitalSignature
extendedKeyUsage=serverAuth
subjectAltName=DNS:localhost,IP:127.0.0.1
EXT
openssl x509 -req -in server.csr -CA ca.pem -CAkey ca.key -out server.pem -days 7 \
    -extfile server.ext 2>/dev/null
rm -f server.csr server.ext
chmod 644 ./*.pem
openssl verify -CAfile ca.pem server.pem
