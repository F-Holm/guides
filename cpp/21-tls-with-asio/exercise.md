# 21 · Exercise: a TLS echo server and a verifying client

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake` ≥ 3.25
- OpenSSL 3.4 or later: the development files, and the command line tool (it creates the test certificates, and the tests use `s_client` and `s_server`)
- `curl` (downloads Asio on the first build)

```sh
sudo apt install build-essential clang cmake ninja-build libssl-dev openssl curl   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build openssl-devel openssl curl        # Fedora
xcode-select --install && brew install cmake ninja openssl@3                       # macOS
```

## Goal

Write `tlsecho`, a TLS 1.3 echo server on Asio coroutines, and `tlsget`, a client that verifies servers properly. When verification fails, `tlsget` must say exactly why. Build a private test PKI with one certificate for each failure, and test your programs against OpenSSL's own client and server.

## Requirements

1. **`scripts/make-certs.sh DIR`** creates, with `openssl`:
   - a test CA;
   - `server` (SAN `DNS:localhost, IP:127.0.0.1, IP:::1`) and `client` (`CN=alice`, `clientAuth`), signed by the CA;
   - `other`, signed by a second CA that nobody trusts;
   - `wronghost`, for `example.com` only;
   - `expired`, valid only in 2020.

   Every key is ECDSA P-256, mode 600.
2. **Contexts**:
   - `make_server_context`: requires TLS 1.3 minimum, loads the certificate chain and the key, and checks that they match. With a client CA, it requires and verifies client certificates;
   - `make_client_context`: trusts a given CA or the system store, has a configurable minimum and maximum version, and an optional client certificate.

   `verify = false` exists for debugging only.
3. **`tlsecho -c CERT -k KEY [-a CLIENT_CA] [-H host] [-p port] [-q]`**:
   - one coroutine per connection, with a 10 s handshake timeout and a 60 s idle timeout;
   - echoes each line;
   - logs the version, the cipher suite and the client's subject (with `-a`);
   - logs failed handshakes with OpenSSL's reason, and `closed without close_notify` on `stream_truncated`;
   - on a normal end, sends `close_notify` (`async_shutdown`, bounded by a timeout);
   - prints totals on `SIGINT`/`SIGTERM`.
4. **`tlsget [-C CA] [-c CERT -K KEY] [-k] [-2] HOST PORT [LINE...]`**:
   - **Connection**: sets SNI for names (not IP addresses), and verifies the chain and the host name with `X509_VERIFY_PARAM_set1_host` or `set1_ip_asc`;
   - **Failure reason**: records why verification failed, in a verify callback that returns OpenSSL's verdict unchanged, and reports `certificate verification failed: <reason> (depth N)`;
   - **Exchange**: prints the protocol, the cipher and the server's subject on stderr, sends the lines (or stdin), prints the replies, and closes with `close_notify`.

   Exit codes: 0 on success, 1 on failure, 2 on usage errors.
5. **Tests**:
   - an in-process C++ test: a verified echo; the system store refusing the private CA; each bad certificate refused with the right reason; `-k` accepting anything; mTLS without a certificate (refused on the first read), with `alice`, and with a certificate from the untrusted CA; TLS 1.2 refused; a key that does not match its certificate;
   - an end-to-end script with the same cases, plus `openssl s_client` against `tlsecho` (verification, TLS 1.3, echo, `-tls1_2` refused), and `tlsget` against `openssl s_server -rev`.

   Generate the certificates at test time: a CTest fixture with CMake, a `certs` target with make.

## Example

Terminal 1:

```console
$ scripts/make-certs.sh certs
make-certs.sh: test certificates in certs
$ tlsecho -c certs/server.pem -k certs/server.key -a certs/ca.pem
listening on [::]:8443 (client certificates required)
tlsecho: [::ffff:127.0.0.1]:36846: TLSv1.3 TLS_AES_256_GCM_SHA384, client CN=alice
tlsecho: [::ffff:127.0.0.1]:36846: closed
tlsecho: [::ffff:127.0.0.1]:36848: handshake failed: peer did not return a certificate (SSL routines)
tlsecho: [::ffff:127.0.0.1]:36858: handshake failed: tlsv1 alert unknown ca (SSL routines)
```

Terminal 2:

```console
$ tlsget -C certs/ca.pem -c certs/client.pem -K certs/client.key localhost 8443 hello
tlsget: TLSv1.3 TLS_AES_256_GCM_SHA384, server CN=localhost (verified)
hello
$ tlsget -C certs/ca.pem localhost 8443 hello
tlsget: TLSv1.3 TLS_AES_256_GCM_SHA384, server CN=localhost (verified)
tlsget: read: tlsv13 alert certificate required (SSL routines)
$ tlsget localhost 8443 hello
tlsget: certificate verification failed: self-signed certificate in certificate chain (depth 1)
```

The last error is not the `unable to get local issuer certificate` of the tests. With `-a`, the server loads the CA into its context's certificate store, and OpenSSL then completes the chain it sends with it: the client receives the server's certificate **and** the CA's. The CA is self-signed and not in the system store, hence the message.

## How to test

```sh
cd solution
make test                    # makes build/certs once, then test_tls + tests/cli.sh
make MODE=asan test
make MODE=tsan test
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build    # the certs fixture runs first
```

## Questions

1. Remove the host name check from `tlsget`. Which test fails, and what could an attacker with a valid certificate for **their own** domain do?
2. Why does the mTLS client without a certificate see a successful handshake?
3. Connect with `openssl s_client -quiet` and press Ctrl-C. What does the server log, and why does it matter more for HTTP/1.0 than for this protocol?

## Stretch goals

- Write `SSLKEYLOGFILE` support in `tlsget` with `SSL_CTX_set_keylog_callback`. Capture a session with `tcpdump`, and decrypt it in Wireshark.
- Serve two names with two certificates, chosen from the SNI with `SSL_CTX_set_client_hello_cb` (or `SSL_CTX_set_tlsext_servername_callback`).
- Add an intermediate CA to `make-certs.sh`, and serve the chain. What happens when the server sends only its own certificate?
- Reload the certificate on `SIGHUP` without dropping connections: build a new `ssl::context`, and use it for new connections only. (Who owns the old context while old sessions still use it?)
- Port the HTTP server of exercise 19 to HTTPS.
