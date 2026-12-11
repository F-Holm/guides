# 27 · Capstone: an encrypted chat

## Goals

- Combine the event-driven server of exercise 19 with the TLS of exercise 23 into **non-blocking TLS**.
- Understand why `SSL_read` can need to *write*, and `SSL_write` to *read*, and how to drive both from `poll`.
- Protect the server against clients that are slow, silent, or not speaking TLS at all.
- Authenticate *users*, not only the server, with **mutual TLS** (client certificates).
- Test a networked, encrypted program end to end.

This exercise uses almost every earlier unit: Make and CMake (02, 03), multi-file programs (05), dynamic memory (08), error handling (14), signals (15), sockets (17), `poll` (19), the cryptography and TLS units (21–23), and the debugging, sanitizer and testing units (24–26).

## Architecture

```
            securechat (client)                         securechatd (server)
 stdin ─► poll ─► SSL_write ─┐                 ┌─ poll loop: listen fd, self-pipe, N clients
                             │  TLS 1.3 / TCP  │     per client: SSL*, state, in-buffer, out-queue
 stdout ◄─ SSL_read ◄─ poll ─┴─────────────────┴─ chat logic (exercise 19): /nick /who /msg /quit
```

Each connection on the server is a small state machine:

```
accept ──► HANDSHAKING ──(SSL_do_handshake == 1)──► READY ──(/quit, EOF, error, too slow)──► DEAD ──► swept
              │  deadline passed / TLS error                                                    ▲
              └─────────────────────────────────────────────────────────────────────────────────┘
```

## Non-blocking TLS

On a non-blocking socket, every OpenSSL I/O call (`SSL_do_handshake`, `SSL_read`, `SSL_write`, `SSL_shutdown`) may return `<= 0` and set:

| `SSL_get_error` | Meaning | What to do |
|-----------------|---------|------------|
| `SSL_ERROR_WANT_READ` | OpenSSL needs more bytes from the socket | wait for `POLLIN`, then **retry the same call** |
| `SSL_ERROR_WANT_WRITE` | OpenSSL needs to send bytes, and the socket buffer is full | wait for `POLLOUT`, then retry |
| `SSL_ERROR_ZERO_RETURN` | the peer sent close_notify | a clean close |
| `SSL_ERROR_SYSCALL` / `SSL_ERROR_SSL` | a fatal error (including EOF without close_notify) | drop the connection; **do not** call `SSL_shutdown` |

The surprising part is that **the direction is not the one you called**. During a handshake, `SSL_read` writes handshake messages; TLS 1.3 *key updates* make `SSL_read` send a reply; and `SSL_write` may first have to read. The robust approach, which the solution uses:

- Always ask `poll` for `POLLIN`. Ask for `POLLOUT` when there is queued output **or** the last call said `WANT_WRITE`.
- On **any** event for a client, try *both* the read and the flush. Each one returns `WANT_*` harmlessly if it cannot progress.
- Read until `WANT_READ`. A single socket read can deliver several TLS records, and OpenSSL keeps the decrypted remainder inside the `SSL` object, where `poll` cannot see it. Stopping early means data sits there until the client sends something else (`SSL_pending` exists for exactly this reason).

### Writing: the retry rule

After `SSL_write` returns `WANT_WRITE`, OpenSSL has already encrypted (part of) the record, and the **retry must pass the same data again**. Two modes make that practical with a growing output queue:

```c
SSL_CTX_set_mode(ctx, SSL_MODE_ENABLE_PARTIAL_WRITE         /* return after each record, like send() */
                    | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER); /* the buffer may move (realloc) between retries */
```

The output queue is only *appended* to while a write is pending, so its start (the bytes being retried) never changes. After a successful write of `n` bytes, the solution drops them from the front of the queue.

## Defending the server

| Threat | Defense |
|--------|---------|
| a client that connects and never handshakes (or sends a ClientHello one byte per minute) | a **handshake deadline** (`-T`, default 10 s); `poll`'s timeout is the time until the nearest deadline |
| a non-TLS client (`nc`, a browser on `http://`) | the handshake fails (`packet length too long`, `http request`), and the connection is dropped and logged |
| a client that stops reading | the output queue limit from exercise 19: past 64 KiB the client is dropped (`too slow`), and nobody else waits |
| a client sending an endless line | `MAX_LINE`, as in exercise 19 |
| a downgrade to an old protocol | `SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION)` |
| renegotiation abuse (TLS 1.2) | `SSL_OP_NO_RENEGOTIATION` |
| a crashed peer | `SIGPIPE` ignored; a fatal TLS error is logged, and the connection dropped |

A server log line per event makes all of this visible:

```
securechatd: ::ffff:127.0.0.1:50014: handshake failed: packet length too long
securechatd: ::ffff:127.0.0.1:50026: handshake failed: http request
securechatd: ::ffff:127.0.0.1:50040: handshake timeout
securechatd: ::ffff:127.0.0.1:42268: alice connected, TLSv1.3 TLS_AES_256_GCM_SHA384 (1 online)
```

## Mutual TLS: who is the user?

Plain TLS proves the **server's** identity to the client. With `-a client-ca.pem`, the server also requires a **client certificate** signed by that CA:

```c
SSL_CTX_load_verify_locations(ctx, "client-ca.pem", NULL);       /* who may issue client certs */
SSL_CTX_set_client_CA_list(ctx, SSL_load_client_CA_file("client-ca.pem"));   /* hint sent to clients */
SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT, NULL);
```

After the handshake, the verified certificate's subject is the user's identity. Here, its Common Name becomes the nick, which can then no longer be changed:

```c
X509 *cert = SSL_get0_peer_certificate(ssl);         /* no reference taken: do not free */
X509_NAME_get_text_by_NID(X509_get_subject_name(cert), NID_commonName, cn, sizeof cn);
```

This replaces passwords: there is nothing to guess and nothing to phish, and revoking a user means not renewing (or revoking) their certificate. The client side presents its certificate with `SSL_CTX_use_certificate_chain_file` and `SSL_CTX_use_PrivateKey_file`. In TLS 1.3, the client finishes its side of the handshake before the server checks its certificate, so a rejected client only learns it from the alert that arrives on its first read (`tlsv13 alert certificate required`).

Certificates for clients carry `extendedKeyUsage=clientAuth`; servers carry `serverAuth`. OpenSSL checks the purpose, so a server certificate cannot be used to log in as a user.

## Closing connections properly

- On a clean close (the client's close_notify, `/quit`, or server shutdown): flush the queued output, then `SSL_shutdown` sends our close_notify. With a non-blocking socket, one call is a best effort: it sends the alert if the socket buffer has room, without waiting for the peer's reply. That is fine for a server that is about to close the socket.
- After a fatal error (`SSL_ERROR_SYSCALL`/`SSL_ERROR_SSL`), never call `SSL_shutdown`. The session is broken, and OpenSSL forbids it.
- A peer that disappears **without** close_notify is reported by OpenSSL 3 as an error (`unexpected eof while reading`). For a chat this is just "connection lost"; for a protocol whose messages have no length (such as HTTP/1.0 bodies), it signals a possible truncation attack.

## Testing it

`tests/chat_test.sh` runs the real programs:

- Interactive clients run in the background with **named pipes** (`mkfifo`) as their stdin and stdout, so the script can `say` a line and `expect` the reply with a timeout. (Exercise 19 used bash's `/dev/tcp`, which cannot speak TLS.)
- `openssl s_client` is a second, independent TLS client. `-brief` ends the session at the end of stdin; `-quiet` implies `-ign_eof` and never does, which the slow-client test uses on purpose.
- The negative cases check the **server log**: plain TCP, idle connections, a missing client certificate, a certificate from another CA, an invalid CN.
- The whole suite runs under ASan/UBSan (`make test MODE=asan`, or `cmake -DSANITIZE=ON` + `ctest`).

## Debugging tips

- `SSLKEYLOGFILE` support plus Wireshark decrypts your own test traffic (see exercise 23's stretch goal).
- `openssl s_client -connect localhost:8443 -CAfile certs/ca.pem -msg -state` shows every handshake message, and is the quickest way to see what a client gets.
- A client that "hangs" after connecting usually means data is stuck in OpenSSL's buffer (read until `WANT_READ`), or `POLLOUT` is never requested after a `WANT_WRITE`.
- Log `SSL_get_error` codes while developing: a `WANT_WRITE` on a read is rare, but the code path must exist.
- Run a single client under gdb/lldb against the server (`gdb --args build/debug/securechat -C certs/ca.pem localhost 8443`), with the server in another terminal.

## Common pitfalls

- Calling `poll` while decrypted bytes wait inside the `SSL` object.
- Only waiting for `POLLIN` after `SSL_read`, when OpenSSL asked to write.
- Shrinking or rewriting the output buffer while a `SSL_write` retry is pending.
- No handshake timeout: idle connections pile up until the server runs out of descriptors.
- Calling `SSL_shutdown` after a fatal error, or blocking in it on a non-blocking socket.
- Trusting the client's *claimed* name. With mutual TLS, use the verified certificate's identity.

## Further reading

- `man 3 SSL_get_error`, `man 3 SSL_write` (the retry rules), `man 3 SSL_CTX_set_mode`, `man 3 SSL_shutdown`
- OpenSSL guide, non-blocking TLS: `man 7 ossl-guide-tls-client-non-block`
- RFC 8446 section 4.6.2 (post-handshake authentication) and section 6.1 (closure alerts)
- Ivan Ristić, *Bulletproof TLS and PKI*, chapters on deployment and client authentication
