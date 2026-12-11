# 23 · TLS

## Goals

- Understand what TLS adds on top of TCP, and what a certificate proves.
- Create a small private certificate authority (CA) and server certificates with the `openssl` CLI.
- Write a TLS server and a TLS client with OpenSSL's `SSL_CTX` and `SSL` API, with **certificate and hostname verification** done right.
- Test TLS endpoints with `openssl s_client` and `openssl s_server`.

## What TLS gives you

Exercises 21 and 22 built the pieces. TLS (Transport Layer Security, the "S" in HTTPS) combines them into a protocol over a TCP connection:

| Property | How |
|----------|-----|
| **Confidentiality** | an AEAD cipher (AES-GCM, ChaCha20-Poly1305) with session keys |
| **Integrity** | the AEAD tag on every record |
| **Server authentication** | the server proves it owns the private key of a **certificate** that a trusted CA signed for this **hostname** |
| **Forward secrecy** | session keys come from an ephemeral (EC)DHE exchange (X25519, often hybrid with ML-KEM in 2026): stealing the server's key later does not decrypt recorded traffic |

TLS 1.3 (RFC 8446) is the current version; TLS 1.2 is still acceptable. SSL 2/3, TLS 1.0 and TLS 1.1 are broken or deprecated: disable them.

## The TLS 1.3 handshake, simplified

```
Client                                              Server
ClientHello: versions, ciphers, key share (X25519), SNI ─►
                         ◄─ ServerHello: chosen cipher, key share
                            {Certificate} {CertificateVerify: signature over the handshake}
                            {Finished}
{Finished} ─►
[application data] ◄────────────────────────────────► [application data]
```

Everything in `{}` is already encrypted. **SNI** (Server Name Indication) tells the server which hostname the client wants, so one IP address can serve many sites.

## Certificates and chains of trust

An X.509 certificate binds a **public key** to an **identity** (hostnames in the *Subject Alternative Name* extension), and is signed by an issuer:

```
Root CA (self-signed, in the client's trust store: /etc/ssl/certs)
  └── signs → [intermediate CA] → signs → server certificate (SAN: DNS:example.com)
```

To trust a server, the client checks:

1. the chain leads to a root in its trust store;
2. every signature is valid, and every certificate is within its validity dates;
3. **the server's certificate matches the hostname** the client wanted. Without this check, *any* valid certificate (for example, one the attacker legitimately got for `attacker.com`) would be accepted. This is the most common TLS bug in real code.

For development, create your own CA and add it to the client's trust **only in that client** (`-CAfile ca.pem`), not system-wide:

```sh
# 1. a CA: a key, and a self-signed certificate with CA:TRUE
openssl req -x509 -new -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes \
    -keyout ca.key -out ca.pem -days 30 -subj "/CN=Guides Test CA"
# 2. a server key and a certificate signing request (CSR)
openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes \
    -keyout server.key -out server.csr -subj "/CN=localhost"
# 3. the CA signs it, with the names clients will use
openssl x509 -req -in server.csr -CA ca.pem -CAkey ca.key -out server.pem -days 7 \
    -extfile <(printf 'subjectAltName=DNS:localhost,IP:127.0.0.1\nextendedKeyUsage=serverAuth')
openssl x509 -in server.pem -text -noout        # inspect it
openssl verify -CAfile ca.pem server.pem        # server.pem: OK
```

A **self-signed** server certificate (the CA and the server are the same) also works, but then the trusted thing *is* the server's certificate. A private CA is closer to production, and lets you rotate server certificates. Tools like `mkcert` automate this, and Let's Encrypt issues real certificates for free.

## The OpenSSL API

```c
#include <openssl/ssl.h>
#include <openssl/err.h>
```

Link with `-lssl -lcrypto` (`pkg-config --libs openssl`).

| Object | What it is |
|--------|------------|
| `SSL_CTX` | configuration shared by many connections: protocol versions, certificates, trust store. Create one per program. |
| `SSL` | one TLS connection, attached to a socket. |

### Server

```c
SSL_CTX *ctx = SSL_CTX_new(TLS_server_method());
SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
SSL_CTX_use_certificate_chain_file(ctx, "server.pem");    /* leaf + intermediates */
SSL_CTX_use_PrivateKey_file(ctx, "server.key", SSL_FILETYPE_PEM);
SSL_CTX_check_private_key(ctx);                            /* do they match? */

int fd = accept(lfd, NULL, NULL);
SSL *ssl = SSL_new(ctx);
SSL_set_fd(ssl, fd);
if (SSL_accept(ssl) <= 0) { ERR_print_errors_fp(stderr); /* plain-TCP client, bad version... */ }
n = SSL_read(ssl, buf, sizeof buf);                        /* like recv, but decrypted */
SSL_write(ssl, buf, n);                                    /* like send, but encrypted */
SSL_shutdown(ssl);                                         /* send close_notify */
SSL_free(ssl);
close(fd);
```

### Client

```c
SSL_CTX *ctx = SSL_CTX_new(TLS_client_method());
SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, NULL);            /* fail the handshake if unverified */
SSL_CTX_set_default_verify_paths(ctx);                     /* the system trust store */
/* or: SSL_CTX_load_verify_locations(ctx, "ca.pem", NULL);    a private CA */

SSL *ssl = SSL_new(ctx);
SSL_set_fd(ssl, tcp_connect(host, port));
SSL_set_tlsext_host_name(ssl, host);                       /* SNI */
SSL_set1_host(ssl, host);                                  /* HOSTNAME VERIFICATION */
if (SSL_connect(ssl) <= 0) {
    fprintf(stderr, "%s\n", X509_verify_cert_error_string(SSL_get_verify_result(ssl)));
}
```

`SSL_VERIFY_PEER` and `SSL_set1_host` are **both** required. The defaults verify nothing: a client with neither encrypts its traffic perfectly, to whoever is in the middle. (`SSL_set1_host` also accepts IP addresses in OpenSSL 3, matching `IP:` SAN entries.)

### Reading the results

```c
SSL_get_version(ssl);                                  /* "TLSv1.3" */
SSL_get_cipher_name(ssl);                              /* "TLS_AES_256_GCM_SHA384" */
X509 *cert = SSL_get1_peer_certificate(ssl);           /* free with X509_free */
X509_NAME_oneline(X509_get_subject_name(cert), buf, sizeof buf);
```

### Errors: `SSL_get_error`

`SSL_read`/`SSL_write` return `<= 0` for very different reasons. Always ask `SSL_get_error(ssl, rc)`:

| Result | Meaning |
|--------|---------|
| `SSL_ERROR_ZERO_RETURN` | the peer sent close_notify: a clean end |
| `SSL_ERROR_WANT_READ` / `WANT_WRITE` | no application data yet (non-blocking sockets, or TLS 1.3 session tickets): poll and retry |
| `SSL_ERROR_SYSCALL` | an I/O error, or EOF **without** close_notify (a possible truncation attack) |
| `SSL_ERROR_SSL` | a protocol error: print `ERR_print_errors_fp` |

### TLS and `poll`

A TLS record can be bigger than what one `SSL_read` returns, so decrypted bytes may wait **inside OpenSSL** while the socket has nothing more to read. Before sleeping in `poll`, drain the connection with `SSL_read` (or check `SSL_pending(ssl)`). And TLS 1.3 servers send *session tickets* after the handshake: a readable socket does not always mean application data. With `SSL_CTX_clear_mode(ctx, SSL_MODE_AUTO_RETRY)`, `SSL_read` returns `WANT_READ` in that case instead of blocking.

## Testing TLS from the command line

```sh
openssl s_client -connect localhost:8443 -CAfile ca.pem -verify_return_error -verify_hostname localhost
openssl s_client -connect localhost:8443 -tls1_2                 # force a version
openssl s_client -connect example.com:443 -servername example.com -brief   # a real server
openssl s_server -accept 8443 -cert server.pem -key server.key -rev     # a test server (reverses lines)
curl --cacert ca.pem https://localhost:8443/
```

`-brief` prints just the protocol, cipher, and verification result.

## Debugging tips

- `ERR_print_errors_fp(stderr)` after every failure: it shows the real reason (`certificate verify failed`, `wrong version number`, `no shared cipher`...).
- `SSL_get_verify_result(ssl)` plus `X509_verify_cert_error_string()` explain verification failures, such as `unable to get local issuer certificate` (a missing CA) or `hostname mismatch`.
- `openssl s_client -state -msg` (or `-trace`) shows the handshake message by message.
- **Wireshark**: to decrypt your own test traffic, set `SSLKEYLOGFILE=keys.log` with clients that support it, or call `SSL_CTX_set_keylog_callback` in your program. Never in production.
- "wrong version number" from the client usually means the server is not speaking TLS on that port (plain HTTP, for example).

## Common pitfalls

- Not verifying the certificate, or verifying it but not the hostname.
- Disabling verification "temporarily" (`SSL_VERIFY_NONE`) and shipping it.
- Treating a `SSL_read` return of 0 (or an EOF without close_notify) as a normal end of data.
- Forgetting `SSL_pending` with `poll`.
- Private keys readable by everyone; serving the leaf certificate without its intermediates.
- Ignoring `SIGPIPE`: a write to a closed TLS connection kills the process (`signal(SIGPIPE, SIG_IGN)`).

## Further reading

- `man 7 ssl`, `man 3 SSL_get_error`, `man 3 SSL_set1_host`, `man 1 openssl-s_client`
- OpenSSL guide, TLS client and server tutorials: `man 7 ossl-guide-tls-client-block` and `ossl-guide-tls-introduction`
- RFC 8446 (TLS 1.3); Mozilla's server-side TLS recommendations: <https://wiki.mozilla.org/Security/Server_Side_TLS>
- *Bulletproof TLS and PKI*, Ivan Ristić
