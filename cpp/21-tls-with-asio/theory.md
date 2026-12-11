# 21 · TLS with Asio

## Goals

- Add TLS to Asio programs with `asio::ssl::context` and `asio::ssl::stream`.
- Verify certificates correctly: the chain, the host name, the validity dates. Explain each failure.
- Require client certificates (mutual TLS), and restrict protocol versions.
- Build a private test PKI, and test against OpenSSL's own `s_client` and `s_server`.

[C exercise 23](../../c/23-tls/theory.md) explains what TLS provides and how certificates chain to a trusted CA. This exercise does the same with Asio. Asio hides the TLS record I/O and leaves certificate policy to you, which is where most real-world TLS bugs are.

## The pieces

```cpp
asio::ssl::context ctx(asio::ssl::context::tls_client);   // configuration, shared by many connections
ctx.load_verify_file("ca.pem");                            // which CAs to trust
ctx.set_verify_mode(asio::ssl::verify_peer);               // and actually check

asio::ssl::stream<tcp::socket> stream(io, ctx);            // one connection: TLS over a TCP socket
asio::connect(stream.lowest_layer(), resolver.resolve(host, port));
stream.handshake(asio::ssl::stream_base::client);          // negotiate, verify, derive keys
asio::write(stream, asio::buffer("hello\n"));              // same API as a socket: encrypted on the wire
```

- `asio::ssl::context` wraps an `SSL_CTX`: certificates, keys, trusted CAs, versions, verify mode. Create it once, share it among connections, and keep it alive longer than every stream that uses it.
- `asio::ssl::stream<Socket>` wraps an `SSL` plus the socket. `async_read_until`, `async_write` and the rest of exercise 18 work on it unchanged, because it models the same stream concepts.
- `native_handle()` returns the `SSL_CTX *` or `SSL *`, for everything Asio does not wrap:

  ```cpp
  SSL_CTX_set_min_proto_version(ctx.native_handle(), TLS1_3_VERSION);   // no Asio option for this
  ```

## The server

```cpp
asio::ssl::context ctx(asio::ssl::context::tls_server);
SSL_CTX_set_min_proto_version(ctx.native_handle(), TLS1_3_VERSION);
ctx.use_certificate_chain_file("server.pem");     // the leaf first, then any intermediates
ctx.use_private_key_file("server.key", asio::ssl::context::pem);

// per connection, in the session coroutine:
asio::ssl::stream<tcp::socket> stream(std::move(socket), ctx);
auto [ec] = co_await stream.async_handshake(asio::ssl::stream_base::server,
                                            asio::cancel_after(10s, use_tuple));
```

The handshake gets its own timeout. Otherwise, a client that connects and sends nothing keeps the coroutine (and its socket) forever.

### Closing: `close_notify` and truncation

TLS has its own end-of-data message, `close_notify`, sent by `stream.async_shutdown()`. If the TCP connection ends without one, reads fail with `asio::ssl::error::stream_truncated`. An attacker who can cut the connection could otherwise make a truncated response look complete. Here, each line is complete on its own, so the server just logs it. A protocol that means "the data ends when the connection closes" must treat truncation as an error.

`openssl s_client -quiet` showed the case in practice. `-quiet` implies `-ign_eof`, so `s_client` did not close at the end of its input. `timeout` killed it, and the server logged:

```
tlsecho: 127.0.0.1:44578: closed without close_notify
```

## Verifying the server: three separate checks

A client that encrypts to an unverified server is talking privately to whoever answered, possibly an attacker in the middle. Verification is three checks, and each one is easy to forget:

1. **The chain**: the certificate was issued, possibly through intermediates, by a CA you trust. `load_verify_file` (a private CA) or `set_default_verify_paths` (the system store), plus `verify_peer`.
2. **The validity period**: OpenSSL checks it as part of the chain.
3. **The name**: the certificate is for the host you meant to reach. Without this check, any valid certificate for **any** site passes. OpenSSL does not do it unless you ask:

   ```cpp
   X509_VERIFY_PARAM *param = SSL_get0_param(stream.native_handle());
   X509_VERIFY_PARAM_set1_host(param, host.c_str(), host.size());   // a DNS name: matches subjectAltName DNS entries
   X509_VERIFY_PARAM_set1_ip_asc(param, "127.0.0.1");                // an IP address: matches IP entries
   ```

Asio also offers `asio::ssl::host_name_verification(host)` as a verify callback. It checks the name too, but outside OpenSSL's verification. When it rejects a certificate, no error code is set, so the client cannot say why, and the server receives `alert internal error`. With `X509_VERIFY_PARAM_set1_host`, the solution's first approach and this one gave:

| Check | Client error | Server log |
|-------|--------------|------------|
| `host_name_verification` callback | (none from OpenSSL) | `tlsv1 alert internal error` |
| `X509_VERIFY_PARAM_set1_host` | `hostname mismatch` | `ssl/tls alert bad certificate` |

**SNI.** A server with many sites needs the name **before** it picks a certificate, so the client sends it in the handshake. Set it for names only: RFC 6066 forbids IP addresses in SNI.

```cpp
SSL_set_tlsext_host_name(stream.native_handle(), host.c_str());
```

### Explaining failures

The verify callback runs once per certificate, from the root (highest depth) down to the server's own (depth 0), with OpenSSL's verdict. Return the verdict unchanged, and record why:

```cpp
stream.set_verify_callback([this](bool preverified, asio::ssl::verify_context &vc) {
    if (!preverified && failure_.empty()) {
        X509_STORE_CTX *sc = vc.native_handle();
        failure_ = std::string(X509_verify_cert_error_string(X509_STORE_CTX_get_error(sc))) +
                   " (depth " + std::to_string(X509_STORE_CTX_get_error_depth(sc)) + ")";
    }
    return preverified;
});
```

The test certificates exercise each failure:

| Server certificate | `tlsget` says |
|--------------------|---------------|
| signed by an untrusted CA | `unable to get local issuer certificate (depth 0)` |
| for `example.com` | `hostname mismatch (depth 0)`, or `IP address mismatch` when connecting by IP |
| expired in 2020 | `certificate has expired (depth 0)` |
| any, with `-k` | connects, and prints `NOT verified` |

`-k` (`verify_none`) exists only for debugging. Shipping it, or a callback that always returns `true`, removes all protection against an attacker in the middle.

## Mutual TLS: verifying clients

The server can demand a certificate from the client too, and check it against a CA:

```cpp
ctx.load_verify_file("ca.pem");
ctx.set_verify_mode(asio::ssl::verify_peer | asio::ssl::verify_fail_if_no_peer_cert);
```

After the handshake, `SSL_get1_peer_certificate` gives the client's certificate. Its subject (`CN=alice`) identifies the client, without a password.

**A TLS 1.3 surprise.** In TLS 1.3 the client finishes its side of the handshake **before** the server has checked the client's certificate. A client without an acceptable certificate sees a successful handshake, and the refusal arrives as an alert on its first read:

```console
$ tlsget -C ca.pem localhost 8443 x
tlsget: TLSv1.3 TLS_AES_256_GCM_SHA384, server CN=localhost (verified)
tlsget: read: tlsv13 alert certificate required (SSL routines)
```

So a successful client handshake does not mean that the server accepted the client.

## Protocol versions and algorithms

TLS 1.0 and 1.1 are obsolete. OpenSSL 3 disables them by default, at its default security level. This server requires TLS 1.3. A client limited to TLS 1.2 (`tlsget -2`, or `openssl s_client -tls1_2`) gets `tlsv1 alert protocol version`, and the server logs `unsupported protocol`.

Leave cipher suites and key exchange groups at the library's defaults, unless a policy requires otherwise: they improve with each release. OpenSSL 3.5, for example, negotiated a **hybrid post-quantum key exchange** by default:

```
Negotiated TLS1.3 group: X25519MLKEM768
```

## A private test PKI

`scripts/make-certs.sh` uses the `openssl` command line tool to build a test CA and certificates for every case: valid, untrusted, wrong host, expired, and a client certificate. The details that matter for real certificates:

- Browsers and OpenSSL's name check use **`subjectAltName`**, not the common name: `DNS:localhost,IP:127.0.0.1,IP:::1`.
- `basicConstraints=CA:TRUE` only on the CA. `extendedKeyUsage=serverAuth` or `clientAuth` on the leaves.
- `-not_before`/`-not_after` (OpenSSL 3.4+) create certificates that are already expired, for tests.
- Keys are ECDSA P-256: small and fast. The private keys are mode 600.

Make tests generate their certificates at test time. Committed certificates expire, and then the tests break on some future morning. With CMake, a **test fixture** guarantees the order:

```cmake
add_test(NAME certs COMMAND scripts/make-certs.sh ${CERTS})
set_tests_properties(certs PROPERTIES FIXTURES_SETUP certs)
set_tests_properties(test_tls cli PROPERTIES FIXTURES_REQUIRED certs)
```

`ctest -R test_tls` then runs `certs` first, automatically.

## Testing against OpenSSL's tools

Your client and server agreeing with each other proves little: both could share the same bug. Test each against an independent implementation:

```sh
openssl s_client -connect 127.0.0.1:8443 -CAfile ca.pem -verify_return_error -verify_hostname localhost -brief
openssl s_server -accept 8443 -cert server.pem -key server.key -rev     # -rev: sends each line back reversed
openssl verify -CAfile ca.pem server.pem                                # the chain alone, offline
openssl x509 -in server.pem -noout -text                                # every field of a certificate
```

## Debugging tips

- **Read the alert.** The side that detects a problem sends an alert, and the other side logs it: `tlsv1 alert unknown ca` (the peer does not trust your CA), `certificate expired`, `bad certificate`, `protocol version`, `certificate required`. Which side reports which error tells you which side's configuration to look at.
- **`openssl s_client -brief`** prints the version, the cipher suite, the peer certificate and the verification result: the fastest way to check a server.
- **Decrypt a capture.** TLS hides everything from `tcpdump`, including your bugs. Clients can log the session secrets in the NSS key log format, which Wireshark reads (*Preferences → Protocols → TLS → (Pre)-Master-Secret log filename*) to decrypt a capture:

  ```console
  $ openssl s_client -connect 127.0.0.1:8443 -CAfile ca.pem -keylogfile keys.log < /dev/null
  $ cut -d' ' -f1 keys.log | sort -u
  #
  CLIENT_HANDSHAKE_TRAFFIC_SECRET
  CLIENT_TRAFFIC_SECRET_0
  EXPORTER_SECRET
  SERVER_HANDSHAKE_TRAFFIC_SECRET
  SERVER_TRAFFIC_SECRET_0
  ```

  curl and browsers do the same when the `SSLKEYLOGFILE` environment variable is set. In your own client, `SSL_CTX_set_keylog_callback` receives these lines. Never enable this in production: anyone with the file can read the traffic.
- **In the debugger**, break in the verify callback, but only where OpenSSL rejected something: the callback also runs for every certificate that passes. `vc.handle_` is the `verify_context`'s private member, which the debugger can read. gdb needs the return types of OpenSSL's functions spelled out, because libcrypto has no debug information:

  ```console
  (gdb) break client.cpp:38 if !preverified
  (gdb) run -C certs/ca.pem localhost 8443 x            (a server with the expired certificate)
  Breakpoint 1, operator() (__closure=0x55555564e758, preverified=false, vc=...) at src/client.cpp:38
  (gdb) print (char*)X509_verify_cert_error_string((int)X509_STORE_CTX_get_error(vc.handle_))
  $1 = 0x7ffff7c932c1 "certificate has expired"
  (gdb) print (int)X509_STORE_CTX_get_error_depth(vc.handle_)
  $2 = 0
  ```

## Common pitfalls

- `verify_none`, or a verify callback that returns `true`, "just to make it work".
- Verifying the chain but not the host name.
- Forgetting SNI. The server then sends its default certificate, which may be for another name.
- Putting the CN, but no `subjectAltName`, in a certificate.
- No handshake timeout.
- Ignoring `stream_truncated` in a protocol where the close marks the end of the data.
- Destroying the `ssl::context` while streams still use it.
- Committing test certificates that expire.

## Further reading

- Asio documentation: *SSL*, `ssl::context`, `ssl::stream`
- `SSL_CTX_set_verify(3)`, `X509_VERIFY_PARAM_set1_host(3)`, `SSL_CTX_set_min_proto_version(3)`, `SSL_CTX_set_keylog_callback(3)`
- `openssl-s_client(1)`, `openssl-s_server(1)`, `openssl-x509(1)`, `openssl-verify(1)`
- RFC 8446 (TLS 1.3), RFC 6125 (verifying names in certificates)
- Martin Georgiev et al., *The Most Dangerous Code in the World: Validating SSL Certificates in Non-Browser Software*
