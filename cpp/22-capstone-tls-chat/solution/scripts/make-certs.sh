#!/usr/bin/env bash
# Creates a private test PKI for the chat in DIR (default: certs/).
#   scripts/make-certs.sh [DIR [USER...]]       default users: alice bob carol
#
#   ca.pem / ca.key           the chat's CA: the server trusts client certificates it signed
#   server.pem / server.key   localhost, 127.0.0.1, ::1
#   USER.pem / USER.key       one client certificate per user: CN=USER is the chat name
#   mallory.pem / .key        a client certificate from another CA (must be refused)
# Run it again with new names to add users: the existing CA is reused.
set -euo pipefail
dir=${1:-certs}
shift || true
users=("$@")
[ ${#users[@]} -gt 0 ] || users=(alice bob carol)
mkdir -p "$dir"
cd "$dir"

key() { openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out "$1" 2> /dev/null; }
ca() {  # ca NAME "COMMON NAME"
    [ -f "$1.pem" ] && return
    key "$1.key"
    openssl req -x509 -new -key "$1.key" -out "$1.pem" -days 3650 -subj "/CN=$2" \
        -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign"
}
leaf() {  # leaf NAME CA "COMMON NAME" EXTENSIONS
    key "$1.key"
    openssl req -new -key "$1.key" -subj "/CN=$3" -out "$1.csr"
    printf '%b' "basicConstraints=CA:FALSE\nkeyUsage=critical,digitalSignature\n$4" > "$1.ext"
    openssl x509 -req -in "$1.csr" -CA "$2.pem" -CAkey "$2.key" -CAcreateserial -days 825 \
        -extfile "$1.ext" -out "$1.pem" 2> /dev/null
    rm -f "$1.csr" "$1.ext"
}

ca ca "Chat CA"
ca other-ca "Untrusted CA"
[ -f server.pem ] || leaf server ca localhost 'extendedKeyUsage=serverAuth\nsubjectAltName=DNS:localhost,IP:127.0.0.1,IP:::1\n'
for u in "${users[@]}"; do
    [[ $u =~ ^[a-z][a-z0-9_-]{0,31}$ ]] || { echo "make-certs.sh: bad user name: $u" >&2; exit 1; }
    leaf "$u" ca "$u" 'extendedKeyUsage=clientAuth\n'
done
[ -f mallory.pem ] || leaf mallory other-ca mallory 'extendedKeyUsage=clientAuth\n'
chmod 600 ./*.key
rm -f ./*.srl
echo "make-certs.sh: certificates for ${users[*]} in $dir"
