# 27 · Capstone: `securechatd`, an encrypted multi-user chat

## Dependencies

- `make` or `cmake`, `gcc` or `clang`, and `pkg-config`
- OpenSSL ≥ 3.0 development files, and the `openssl` command-line tool
- `netcat-openbsd` for the negative tests

```sh
sudo apt install build-essential cmake pkg-config libssl-dev openssl netcat-openbsd  # Debian/Ubuntu
sudo dnf install gcc make cmake pkgconf-pkg-config openssl-devel openssl nmap-ncat   # Fedora
brew install cmake pkg-config openssl@3 netcat                                       # macOS
```

## Goal

Turn exercise 19's `poll`-based chat server into a TLS server, without threads or `fork`, together with a verifying client. It should run safely on a network you do not control. Optionally, users are authenticated by client certificates.

## Requirements

### Server: `securechatd [-p PORT] [-a CLIENT_CA] [-T HANDSHAKE_MS] <cert.pem> <key.pem>`

1. **One thread, one `poll` loop**, non-blocking sockets and `SSL` objects (`SSL_set_accept_state`, `SSL_do_handshake`). Every `WANT_READ`/`WANT_WRITE` must be handled by waiting in `poll`, never by blocking.
2. The **chat protocol of exercise 19**, unchanged: a welcome line, `/nick`, `/who`, `/msg`, `/quit`, broadcasts, join/leave announcements, `MAX_LINE`, and the 64 KiB per-client output limit (`too slow`). Clients still in their handshake are invisible: they are not in `/who`, and are neither announced nor sent broadcasts.
3. **Handshake deadline** (default 10 s; `-T` for tests). The `poll` timeout must follow the nearest deadline, with no busy loop.
4. Failed handshakes are logged with OpenSSL's reason (`http request`, `packet length too long`, `certificate verify failed`, ...) and never affect other clients.
5. TLS ≥ 1.2, renegotiation disabled, `SIGPIPE` ignored. close_notify is sent on clean closes, and never after fatal errors.
6. **Mutual TLS** with `-a CLIENT_CA`: clients must present a certificate issued by that CA. The certificate's CN is the nick: `/nick` is refused, a second connection with the same CN is rejected, and a CN that is not a valid nick is rejected.
7. `SIGINT`/`SIGTERM`: tell everyone `* server shutting down`, flush for up to 1 s, send close_notify, and exit with status 0 (the self-pipe trick of exercise 19).

### Client: `securechat [-C CAFILE] [-n NAME] [-c CERT -k KEY] <host> <port>`

8. Exercise 23's verifying client (CA, hostname check, SNI, and a `poll` relay between stdin and the connection), plus an optional client certificate.

### Tests and build

9. `tests/gen-certs.sh`: a CA, a server certificate (localhost/127.0.0.1, `serverAuth`), client certificates for `alice` and `bob` (`clientAuth`), one from an unrelated CA, and one whose CN is not a valid nick. Private keys with mode 0600.
10. `tests/chat_test.sh` (end to end, real TLS clients through named pipes):
    - the complete chat session of exercise 19's test, over TLS;
    - `openssl s_client` used as a chat client;
    - a plain TCP client, an idle connection (handshake timeout), and a client that rejects a server from another CA;
    - a client that stops reading is dropped as `too slow`, while the others are unaffected;
    - mutual TLS: CN-based nicks, `/nick` refused, duplicate CN rejected, a missing certificate, the wrong CA, and an invalid CN;
    - shutdown with exit status 0.
11. Make and CMake builds; the tests pass under ASan/UBSan, with gcc and clang.

## Example

```
$ make certs                      # tests/gen-certs.sh certs
$ ./build/release/securechatd -a certs/ca.pem certs/server.pem certs/server.key
securechatd: listening on port 8443 (client certificates required)
securechatd: ::ffff:127.0.0.1:42268: alice connected, TLSv1.3 TLS_AES_256_GCM_SHA384 (1 online)

# another terminal
$ ./build/release/securechat -C certs/ca.pem -c certs/alice.pem -k certs/alice.key localhost 8443
securechat: connected, TLSv1.3 TLS_AES_256_GCM_SHA384
* welcome, alice! commands: /nick /who /msg /quit
/who
* online: alice
```

## Stretch goals

- `SSLKEYLOGFILE` support in the client, and a Wireshark capture of a chat session that you decrypt yourself.
- Certificate revocation: load a CRL (`X509_STORE_add_crl`, `X509_V_FLAG_CRL_CHECK`) and show that a revoked `bob` is refused.
- Hot reload of the server certificate on `SIGHUP`, without dropping connected clients (`SSL_CTX` reference counting).
- Replace `poll` with `epoll` (Linux), and measure with 1,000 TLS clients.
- End-to-end encryption between users with exercise 22's X25519 sealed boxes, so the server only relays ciphertext. What does the server still learn?
- Containerize the server (see the Docker guide), with the certificates as mounted secrets.
