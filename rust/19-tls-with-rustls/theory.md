# 19 · TLS with rustls

## Goals

- Know what TLS guarantees, and what certificates have to do with it.
- Create a development certificate authority (CA) with `rcgen`.
- Wrap tokio sockets with `tokio-rustls`, on both sides.
- Identify clients by their certificates (mutual TLS).
- Recognize handshake errors, and test them.

## What TLS provides

1. **Confidentiality and integrity**: each record is sealed with an AEAD (exercise 18).
2. **Authentication**: the server proves that it owns the key of a certificate issued for its name. With mutual TLS, so does the client.
3. **Forward secrecy**: session keys come from an ephemeral key exchange. Stealing the server's key later does not reveal old sessions.

Without the second, the first is worth little: you would have a private conversation with an unknown party.

## Certificates

A certificate binds a **public key** to **names**, and an **issuer** signs it. To verify a server, the client checks that:

- a chain of signatures leads from the certificate to a root that the client already trusts;
- the name that the client wanted is in the **subject alternative names** (the common name is ignored);
- the current time is inside the validity period;
- the purposes are right: `serverAuth` for servers, `clientAuth` for clients.

On the Internet, public authorities issue certificates (Let's Encrypt does it for free). Between your own services, use a CA of your own, and trust only that one.

### A development CA with `rcgen`

```rust
let mut p = CertificateParams::new(Vec::new())?;
p.distinguished_name.push(DnType::CommonName, "Notes development CA");
p.is_ca = IsCa::Ca(BasicConstraints::Constrained(0));
p.key_usages = vec![KeyUsagePurpose::KeyCertSign, KeyUsagePurpose::CrlSign];
let key = KeyPair::generate()?;
let ca_pem = p.self_signed(&key)?.pem();
let ca = Issuer::new(p, key);

let mut p = CertificateParams::new(vec!["localhost".into(), "127.0.0.1".into()])?;   // the names
p.extended_key_usages = vec![ExtendedKeyUsagePurpose::ServerAuth];
let key = KeyPair::generate()?;
let server_pem = p.signed_by(&key, &ca)?.pem();
```

The CA's key is the most valuable secret of all: whoever has it can be anyone. Servers and clients need only the CA's **certificate**.

## rustls

rustls is a TLS library in Rust, with no unsafe protocol versions or algorithms to disable. It does the protocol, and a **provider** does the cryptography:

| Provider | |
|----------|--|
| `aws-lc-rs` (default) | fast, post-quantum key exchange; compiles C code |
| `ring` | easier to build and cross-compile; no post-quantum algorithms, and rustls now marks it as deprecated for that reason |

`builder_with_provider` names it. The older `builder()` uses a process-wide default, and panics if two providers are compiled in and none was chosen.

A configuration is expensive to build and cheap to share. Create it once, in an `Arc`.

### Client

```rust
let mut roots = RootCertStore::empty();
for cert in CertificateDer::pem_file_iter("certs/ca.pem")? { roots.add(cert?)?; }

let config = ClientConfig::builder_with_provider(provider())
    .with_safe_default_protocol_versions()?              // TLS 1.2 and 1.3
    .with_root_certificates(roots)
    .with_no_client_auth();

let tcp = TcpStream::connect(addr).await?;
let name = ServerName::try_from("localhost")?;           // the name that must be in the certificate
let tls = TlsConnector::from(Arc::new(config)).connect(name, tcp).await?;
```

For public servers, fill the store from `webpki_roots::TLS_SERVER_ROOTS` (Mozilla's list, compiled in), or use `rustls-platform-verifier` (the operating system's store).

### Server

```rust
let config = ServerConfig::builder_with_provider(provider())
    .with_safe_default_protocol_versions()?
    .with_no_client_auth()
    .with_single_cert(chain, key)?;                      // checks that they match
let acceptor = TlsAcceptor::from(Arc::new(config));

let (tcp, peer) = listener.accept().await?;
let acceptor = acceptor.clone();
tokio::spawn(async move {
    let tls = timeout(Duration::from_secs(5), acceptor.accept(tcp)).await??;
    ...
});
```

The handshake goes **inside the task**, with a **timeout**. In the accept loop, a client that connects and stays silent would block everyone else.

The resulting `TlsStream` implements `AsyncRead` and `AsyncWrite`, so the code of exercise 15 works on it unchanged: `Framed::new(tls, LinesCodec::new())`.

## Mutual TLS

The server can ask for a certificate too:

```rust
let verifier = WebPkiClientVerifier::builder_with_provider(Arc::new(client_roots), provider());
let verifier = verifier.build()?;                            // required
// or: verifier.allow_unauthenticated().build()?             // optional, but valid if present
ServerConfig::builder_with_provider(provider())
    .with_safe_default_protocol_versions()?
    .with_client_cert_verifier(verifier)
```

After the handshake, the certificate says who the client is:

```rust
let certs = tls.get_ref().1.peer_certificates();             // the leaf is certs[0]
let (_, cert) = X509Certificate::from_der(&certs[0])?;       // x509-parser
let name = cert.subject().iter_common_name().next();         // "alice"
```

- TLS **authenticates** (this is alice). Your program **authorizes** (alice may read this note).
- In TLS 1.3, the client finishes its handshake before the server has checked the client's certificate. A refusal arrives at the client's **first read**, not in `connect`.
- Mutual TLS suits communication between services. For people, passwords or passkeys over ordinary TLS are more practical.

## ALPN

Both sides can list application protocols (`h2`, `http/1.1`, or your own). They must have one in common, or the handshake fails. This catches clients that connect to the wrong port, and lets one port serve several protocols.

```rust
config.alpn_protocols = vec![b"notes/1".to_vec()];
```

## Closing

TCP cannot tell whether the other side finished, or an attacker on the network cut the connection. TLS sends a `close_notify` alert at the end. rustls reports the difference:

- `close_notify`, then the end: `read` returns `Ok(0)`;
- the end without it: an `UnexpectedEof` error, "peer closed connection without sending TLS close_notify".

So call `shutdown().await` on the stream before dropping it. If your protocol says where each message ends (lengths, lines), truncation is detected there as well.

## Reading the errors

From `tlsinfo`, the exercise's diagnostic command, against badssl.com:

| Error | Meaning |
|-------|---------|
| `invalid peer certificate: UnknownIssuer` | the root is not trusted, or the server did not send an intermediate |
| `certificate expired: verification time ...` | check both the certificate and the clock |
| `certificate not valid for name "wrong.host..."; certificate is only valid for DnsName(...)` | the name is not in the SANs |
| `received fatal alert: HandshakeFailure` | no version or algorithm in common |
| `received fatal alert: CertificateRequired` | the server wants a client certificate |
| `InvalidCertificate(...)`, `BadSignature`, `KeyMismatch` at startup | the key does not belong to the certificate |

An error that starts with "received fatal alert" was found by **the other side**: its log has the details.

## Debugging tips

- **`openssl s_client`** is the best second opinion:

  ```console
  $ openssl s_client -connect localhost:8443 -CAfile certs/ca.pem -cert certs/alice.pem -key certs/alice.key -alpn notes/1 -brief
  Protocol version: TLSv1.3
  Ciphersuite: TLS_AES_256_GCM_SHA384
  Peer certificate: CN=localhost
  Verification: OK
  Negotiated TLS1.3 group: X25519MLKEM768
  ```

  Without `-brief` it prints the whole chain. `-tls1_2` forces a version. `-servername` sets the name that is sent (SNI).
- **Look at a certificate**: `openssl x509 -in server.pem -noout -text`. Check a chain with `openssl verify -CAfile ca.pem server.pem`.
- **rustls's own log**: it uses the `log` crate, which `tracing-subscriber` also collects. `RUST_LOG=rustls=debug` shows the suite and protocol chosen, and the alerts sent.
- **See the traffic** in Wireshark: set `config.key_log = Arc::new(KeyLogFile::new())`, and run with `SSLKEYLOGFILE=keys.txt`. Never in production: that file decrypts everything.
- **In tests, read after connecting.** Otherwise a refused client certificate looks like a success.

## Common pitfalls

- Disabling verification "for now" with a `dangerous()` verifier. Use a development CA instead: it takes two commands.
- Putting the server's name only in the common name.
- Sending only the leaf certificate, when there are intermediates. Browsers often hide the problem, other clients do not.
- The handshake in the accept loop, or with no timeout.
- Forgetting renewal. Certificates expire, so reload them without a restart (`ResolvesServerCert`), and alert before the date.
- Committing private keys. This unit's `.gitignore` excludes `*.key` and `*.pem`.

## Further reading

- docs.rs: `rustls` (its manual is part of the documentation), `tokio-rustls`, `rcgen`
- RFC 8446 (TLS 1.3), RFC 5280 (certificates)
- badssl.com, for testing clients
- *The Illustrated TLS 1.3 Connection*, tls13.xargs.org
