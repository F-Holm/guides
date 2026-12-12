# 19 · Exercise: private notes over mutual TLS

## Dependencies

- Rust ≥ 1.88 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- A C compiler, to build `aws-lc-rs`: `sudo apt install build-essential`
- The crates `tokio-rustls` 0.26, `rcgen` 0.14, `x509-parser`, `webpki-roots`, `time`, `tokio`, `tokio-util`, `tokio-stream`, `futures-util`, `tracing` and `tracing-subscriber` (Cargo downloads them)
- The `openssl` command, to inspect certificates and connect by hand: `sudo apt install openssl`

## Goal

Write a server that keeps one private note for each client. It has no passwords: a client's certificate says who it is. You will also write the authority that issues the certificates, a client, and a tool that describes any TLS server.

## The programs

```
mkcerts DIR ca                     DIR/ca.pem and DIR/ca.key
mkcerts DIR server NAME...         DIR/server.pem and .key, valid for those names and addresses
mkcerts DIR client NAME            DIR/NAME.pem and .key
noted DIR ADDR [--optional]        the server
note DIR NAME|- HOST:PORT          the client: each line of its input is a command
tlsinfo HOST[:PORT]                describes a public server's session and certificates
```

## The protocol

Lines, as in exercise 15, over TLS with the ALPN protocol `notes/1`.

| Client sends | Server replies |
|--------------|----------------|
| `WHOAMI` | `you are alice`, or `you are anonymous` |
| `SET text` | `OK` |
| `GET` | `NOTE text`, or `ERR no note` |
| `QUIT` | `BYE`, and a clean close |

Without a certificate, `SET` and `GET` reply `ERR a client certificate is required`.

## Requirements

1. **`pki`**: a `Ca` that can be created, saved and loaded.
   - It issues server certificates (SANs, `serverAuth`) and client certificates (common name, `clientAuth`), valid for 90 days by default.
   - Keys are created with mode 0600, and files are never overwritten.
2. **`tls`**: server and client configurations from PEM text, with an explicit provider. Client certificates are required or optional. The client trusts only the given CA.
3. **`server`**: a task per connection, with the handshake inside it and limited to 5 seconds.
   - It logs the identity, the TLS version and the cipher suite.
   - It ends each connection with `close_notify`, and shuts down cleanly.
4. **`client`**: `connect(addr, name, config)`, where the name to verify is independent of the address; `request`; `close`.
5. **Tests**, with certificates generated in each one:
   - two identities with separate notes, which survive a reconnection;
   - the client refuses an unknown CA **with the same name**, a wrong host name, an expired certificate, and a client certificate used by a server;
   - the server refuses a missing certificate, one from another CA, and an expired one; in optional mode it still refuses invalid ones;
   - a key that does not match its certificate fails at startup;
   - a connection cut by a proxy gives `UnexpectedEof`, unlike the clean end after `QUIT`;
   - a silent client, and one that speaks plain HTTP, do not delay the others.

## Example

```console
$ mkcerts certs ca; mkcerts certs server localhost 127.0.0.1; mkcerts certs client alice
$ openssl verify -CAfile certs/ca.pem certs/server.pem certs/alice.pem
certs/server.pem: OK
certs/alice.pem: OK
$ noted certs 127.0.0.1:8443 &
INFO noted: listening on 127.0.0.1:8443, client certificates: Required
$ printf 'WHOAMI\nSET buy milk\nGET\n' | note certs alice localhost:8443
INFO notes_tls::server: connected peer=127.0.0.1:38514 identity="alice" version=TLSv1_3 cipher=TLS13_AES_256_GCM_SHA384
you are alice
OK
NOTE buy milk
$ echo WHOAMI | note certs - localhost:8443
WARN notes_tls::server: handshake: peer sent no certificates peer=127.0.0.1:38518
note: received fatal alert: CertificateRequired
```

```console
$ tlsinfo www.rust-lang.org
version  TLSv1_3
cipher   TLS13_AES_128_GCM_SHA256
group    X25519MLKEM768
alpn     h2
cert 0   CN=rust-lang.org
         issued by C=US, O=Let's Encrypt, CN=YR2
         valid until Feb 19 00:50:21 2027 +00:00
         DNSName(rust-lang.org), DNSName(www.rust-lang.org)
...
$ tlsinfo expired.badssl.com
tlsinfo: expired.badssl.com: invalid peer certificate: certificate expired: ...
```

## Questions

1. Connect with `openssl s_client` as alice, then with `-alpn h2`, then with `-tls1_2`. What does the server's log say each time?
2. Why does `Client::connect` succeed without a certificate, even though the server requires one? Change the test's helper so that it does not send `WHOAMI`: which tests fail?
3. Alice's laptop is stolen. How do you stop her old certificate from working? Compare a certificate revocation list, short validity periods, and a list of accepted names in the server.
4. Move `acceptor.accept` to the accept loop. Which test fails, and why?
5. `server` gets its identity from the common name. What stops a client from creating a certificate that says `alice`? What could a compromised CA do?
6. `X25519MLKEM768` combines two key exchanges. Why both? And why is the key exchange more urgent to protect against future quantum computers than the signatures?

## Stretch goals

- Revocation: create a CRL with `rcgen`, and pass it to `WebPkiClientVerifier` with `with_crls`.
- Reload the server's certificate on `SIGHUP`, through a `ResolvesServerCert`, without dropping connections.
- Serve exercise 16's `shorty` over HTTPS.
- Send a certificate signing request: the client generates its own key, and the CA signs it without ever seeing it (`CertificateSigningRequestParams`).
