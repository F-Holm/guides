#!/usr/bin/env bash
# Creates a private test PKI in DIR (default: certs/). Never use these in production.
#
#   ca.pem / ca.key             "Guide Test CA": the clients trust this
#   server.pem / server.key     localhost, 127.0.0.1, ::1; signed by the CA
#   client.pem / client.key     "alice", for client authentication (mTLS); signed by the CA
#   other-ca.pem, other.pem/.key  a server certificate from a CA nobody trusts
#   wronghost.pem / .key        signed by the CA, but for example.com only
#   expired.pem / .key          signed by the CA, valid only in 2020
#
# Keys are ECDSA P-256: small, fast, and supported everywhere.
set -euo pipefail
dir=${1:-certs}
mkdir -p "$dir"
cd "$dir"

key() { openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -out "$1" 2> /dev/null; }

# A self-signed CA certificate: basicConstraints CA:TRUE, may sign certificates.
ca() {  # ca NAME "COMMON NAME"
    key "$1.key"
    openssl req -x509 -new -key "$1.key" -out "$1.pem" -days 3650 -subj "/CN=$2" \
        -addext "basicConstraints=critical,CA:TRUE" -addext "keyUsage=critical,keyCertSign,cRLSign"
}

# A leaf certificate signed by a CA.
leaf() {  # leaf NAME CA "COMMON NAME" EXTENSIONS [extra x509 options...]
    local name=$1 ca=$2 cn=$3 ext=$4
    shift 4
    key "$name.key"
    openssl req -new -key "$name.key" -subj "/CN=$cn" -out "$name.csr"
    printf '%b' "$ext" > "$name.ext"
    openssl x509 -req -in "$name.csr" -CA "$ca.pem" -CAkey "$ca.key" -CAcreateserial \
        -extfile "$name.ext" -out "$name.pem" "$@" 2> /dev/null
    rm -f "$name.csr" "$name.ext"
}

server_ext='basicConstraints=CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=serverAuth\n'

ca ca "Guide Test CA"
ca other-ca "Untrusted CA"
leaf server ca localhost "${server_ext}subjectAltName=DNS:localhost,IP:127.0.0.1,IP:::1\n" -days 825
leaf client ca alice 'basicConstraints=CA:FALSE\nkeyUsage=critical,digitalSignature\nextendedKeyUsage=clientAuth\n' -days 825
leaf other other-ca localhost "${server_ext}subjectAltName=DNS:localhost,IP:127.0.0.1,IP:::1\n" -days 825
leaf wronghost ca example.com "${server_ext}subjectAltName=DNS:example.com\n" -days 825
leaf expired ca localhost "${server_ext}subjectAltName=DNS:localhost,IP:127.0.0.1,IP:::1\n" \
    -not_before 20200101000000Z -not_after 20200201000000Z
chmod 600 ./*.key
rm -f ./*.srl
echo "make-certs.sh: test certificates in $dir"
