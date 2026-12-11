# 23 · Exercise: a TLS echo server and a verifying client

## Dependencies

- `make` or `cmake`, `gcc` or `clang`, and `pkg-config`
- OpenSSL ≥ 3.0 development files (`libssl` and `libcrypto`), and the `openssl` command-line tool for certificates and testing
- `netcat-openbsd` for the plain-TCP test

```sh
sudo apt install build-essential cmake pkg-config libssl-dev openssl netcat-openbsd  # Debian/Ubuntu
sudo dnf install gcc make cmake pkgconf-pkg-config openssl-devel openssl nmap-ncat   # Fedora
brew install cmake pkg-config openssl@3 netcat                                       # macOS
```

## Goal

Secure a line-based echo service with TLS. Both programs must interoperate with `openssl s_client` and `openssl s_server`, and the client must reject every server it should not trust.

## Requirements

1. `tests/gen-certs.sh <dir>` creates a private CA (`ca.pem`, `ca.key`), and a server certificate signed by it (`server.pem`, `server.key`) with SAN `DNS:localhost, IP:127.0.0.1`. It also creates a second, unrelated CA (`other-ca.pem`) for negative tests. Private keys get mode 0600.
2. `tls-server [-p PORT] <cert.pem> <key.pem>` (default port 8443):
   - one `SSL_CTX` with a minimum of TLS 1.2, the certificate chain loaded, and a key check (`SSL_CTX_check_private_key`);
   - `fork` per connection (exercise 17), with zombies reaped;
   - logs the peer address, protocol and cipher after each handshake, and handshake failures with the OpenSSL reason. A failed handshake (for example a plain-TCP client) never affects other clients;
   - echoes data until the client sends close_notify or disconnects, then sends close_notify itself.
3. `tls-client [-C CAFILE] [-n NAME] <host> <port>`:
   - verifies the server's certificate against `CAFILE`, or the system trust store if `-C` is not given; and verifies that it matches `NAME` (default: `host`) with `SSL_set1_host`. Also sends SNI;
   - on a verification failure, prints `tls-client: certificate verification failed: <reason>` and exits with status 1;
   - after the handshake, prints `connected: <version> <cipher>, peer: <subject>` to `stderr`;
   - then relays `stdin` to the server and the server's data to `stdout`, with a `poll` loop that handles `SSL_pending` and `SSL_ERROR_WANT_READ`. At the end of stdin it sends close_notify, and keeps reading until the server closes.
4. `tests/tls_test.sh` checks:
   - client ↔ server echo; `openssl s_client` → server (`Verify return code: 0 (ok)`); client → `openssl s_server -rev`;
   - the client rejects: the wrong CA (`other-ca.pem`), the system trust store (our private CA is not in it), and a hostname that does not match (`-n example.com`);
   - the server refuses TLS 1.1 and accepts TLS 1.2 and 1.3;
   - a plain-TCP client that sends garbage does not crash the server, and the next TLS client is still served.
5. The certificates are generated at test time and never committed (`c/.gitignore` ignores `*.pem`, `*.key`).

## Example

```
$ tests/gen-certs.sh certs
$ ./build/release/tls-server -p 8443 certs/server.pem certs/server.key &
tls-server: listening on port 8443
$ echo hello | ./build/release/tls-client -C certs/ca.pem localhost 8443
tls-server: ::ffff:127.0.0.1:51234 TLSv1.3 TLS_AES_256_GCM_SHA384
connected: TLSv1.3 TLS_AES_256_GCM_SHA384, peer: /CN=localhost
hello
$ echo hello | ./build/release/tls-client -C certs/other-ca.pem localhost 8443
tls-client: certificate verification failed: unable to get local issuer certificate
$ echo hello | ./build/release/tls-client -C certs/ca.pem -n example.com localhost 8443
tls-client: certificate verification failed: hostname mismatch
```

## Stretch goals

- **Mutual TLS**: `-a client-ca.pem` makes the server require a client certificate (`SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT`), and the client sends one with `-c cert -k key`.
- `SSL_CTX_set_keylog_callback`, behind an environment variable, so you can decrypt your own test traffic in Wireshark.
- Replace `fork` with exercise 19's `poll` loop and non-blocking `SSL` objects (this is the core of exercise 27).
- Reload the certificate on `SIGHUP` without dropping existing connections.
