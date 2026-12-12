//! Client and server on localhost, with certificates made for each test.
use std::io::ErrorKind;
use std::net::SocketAddr;
use std::time::{Duration, Instant};

use notes_tls::client::Client;
use notes_tls::pki::{Ca, Pair, Validity};
use notes_tls::server::Server;
use notes_tls::tls::{ClientAuth, client_config, server_config};
use tokio::io::{AsyncReadExt, AsyncWriteExt};
use tokio::net::{TcpListener, TcpStream};
use tokio::task::JoinHandle;
use tokio_util::sync::CancellationToken;

struct Running {
    addr: SocketAddr,
    ca: Ca,
    shutdown: CancellationToken,
    task: JoinHandle<()>,
}

impl Running {
    async fn start(auth: ClientAuth) -> Running {
        Running::start_with(auth, |ca| {
            ca.issue_server(&["localhost", "127.0.0.1"], Validity::default())
                .unwrap()
        })
        .await
    }

    async fn start_with(auth: ClientAuth, identity: impl Fn(&Ca) -> Pair) -> Running {
        let ca = Ca::new("Test CA").unwrap();
        let config = server_config(&identity(&ca), &ca.pair().cert, auth).unwrap();
        let server = Server::bind("127.0.0.1:0", config).await.unwrap();
        let shutdown = CancellationToken::new();
        let addr = server.local_addr().unwrap();
        Running {
            addr,
            ca,
            shutdown: shutdown.clone(),
            task: tokio::spawn(server.run(shutdown)),
        }
    }

    /// Connects and asks WHOAMI: with TLS 1.3, a client only learns that its
    /// certificate was refused when it reads.
    async fn connect(
        &self,
        name: &str,
        ca: &str,
        identity: Option<&Pair>,
    ) -> std::io::Result<(Client, String)> {
        let config = client_config(ca, identity).unwrap();
        let mut client = Client::connect(&self.addr.to_string(), name, config).await?;
        let who = client.request("WHOAMI").await?;
        Ok((client, who))
    }

    async fn error(&self, name: &str, ca: &str, identity: Option<&Pair>) -> String {
        self.connect(name, ca, identity)
            .await
            .err()
            .expect("the connection should fail")
            .to_string()
    }

    fn client(&self, name: &str) -> Pair {
        self.ca.issue_client(name, Validity::default()).unwrap()
    }

    fn ca_pem(&self) -> &str {
        &self.ca.pair().cert
    }
}

#[tokio::test]
async fn each_identity_has_its_own_note() {
    let s = Running::start(ClientAuth::Required).await;
    let (alice, bob) = (s.client("alice"), s.client("bob"));
    let (mut a, who) = s
        .connect("localhost", s.ca_pem(), Some(&alice))
        .await
        .unwrap();
    assert_eq!(who, "you are alice");
    assert_eq!(a.request("GET").await.unwrap(), "ERR no note");
    assert_eq!(a.request("SET buy milk").await.unwrap(), "OK");

    let (mut b, who) = s
        .connect("127.0.0.1", s.ca_pem(), Some(&bob))
        .await
        .unwrap();
    assert_eq!(who, "you are bob");
    assert_eq!(b.request("GET").await.unwrap(), "ERR no note");

    // The note belongs to the identity, not to the connection.
    a.close().await.unwrap();
    let (mut a, _) = s
        .connect("localhost", s.ca_pem(), Some(&alice))
        .await
        .unwrap();
    assert_eq!(a.request("GET").await.unwrap(), "NOTE buy milk");

    s.shutdown.cancel();
    tokio::time::timeout(Duration::from_secs(5), s.task)
        .await
        .expect("shutdown hangs")
        .unwrap();
}

#[tokio::test]
async fn the_client_verifies_the_server() {
    let s = Running::start(ClientAuth::Optional).await;
    let other = Ca::new("Test CA").unwrap(); // the same name, another key
    assert!(s.connect("localhost", s.ca_pem(), None).await.is_ok());
    let e = s.error("localhost", &other.pair().cert, None).await;
    assert!(e.starts_with("invalid peer certificate: "), "{e}");
    let e = s.error("example.com", s.ca_pem(), None).await;
    assert!(e.contains("not valid for name \"example.com\""), "{e}");

    let expired = |ca: &Ca| {
        ca.issue_server(&["localhost"], Validity { from: -10, to: -1 })
            .unwrap()
    };
    let s = Running::start_with(ClientAuth::Optional, expired).await;
    let e = s.error("localhost", s.ca_pem(), None).await;
    assert!(e.contains("certificate expired"), "{e}");

    // A valid certificate, but for a client: wrong purpose.
    let s = Running::start_with(ClientAuth::Optional, |ca| {
        ca.issue_client("localhost", Validity::default()).unwrap()
    })
    .await;
    assert!(s.connect("localhost", s.ca_pem(), None).await.is_err());
}

#[tokio::test]
async fn the_server_verifies_the_client() {
    let s = Running::start(ClientAuth::Required).await;
    let e = s.error("localhost", s.ca_pem(), None).await;
    assert!(e.contains("CertificateRequired"), "{e}");
    let stranger = Ca::new("Other CA")
        .unwrap()
        .issue_client("alice", Validity::default())
        .unwrap();
    let e = s.error("localhost", s.ca_pem(), Some(&stranger)).await;
    assert!(e.contains("received fatal alert"), "{e}");
    let expired =
        s.ca.issue_client("alice", Validity { from: -10, to: -1 })
            .unwrap();
    let e = s.error("localhost", s.ca_pem(), Some(&expired)).await;
    assert!(
        e.contains("received fatal alert: CertificateExpired"),
        "{e}"
    );
}

#[tokio::test]
async fn anonymous_clients_have_no_note() {
    let s = Running::start(ClientAuth::Optional).await;
    let (mut c, who) = s.connect("localhost", s.ca_pem(), None).await.unwrap();
    assert_eq!(who, "you are anonymous");
    assert_eq!(
        c.request("SET x").await.unwrap(),
        "ERR a client certificate is required"
    );
    // Optional does not mean unverified.
    let stranger = Ca::new("Other CA")
        .unwrap()
        .issue_client("alice", Validity::default())
        .unwrap();
    assert!(
        s.connect("localhost", s.ca_pem(), Some(&stranger))
            .await
            .is_err()
    );
}

#[tokio::test]
async fn a_key_for_another_certificate_is_refused_at_startup() {
    let ca = Ca::new("Test CA").unwrap();
    let mut pair = ca
        .issue_server(&["localhost"], Validity::default())
        .unwrap();
    pair.key = ca
        .issue_server(&["localhost"], Validity::default())
        .unwrap()
        .key;
    let e = server_config(&pair, &ca.pair().cert, ClientAuth::Required).unwrap_err();
    assert!(e.to_string().contains("KeyMismatch"), "{e}");
}

/// A proxy that forwards both ways until `cut` is cancelled, then closes the
/// connection, as an attacker on the network could.
async fn cutting_proxy(upstream: SocketAddr, cut: CancellationToken) -> SocketAddr {
    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
    let addr = listener.local_addr().unwrap();
    tokio::spawn(async move {
        let (mut down, _) = listener.accept().await.unwrap();
        let mut up = TcpStream::connect(upstream).await.unwrap();
        tokio::select! {
            _ = tokio::io::copy_bidirectional(&mut down, &mut up) => {}
            () = cut.cancelled() => {}
        }
        let _ = down.shutdown().await; // a TCP close, with no close_notify
    });
    addr
}

#[tokio::test]
async fn a_cut_connection_is_not_a_clean_end() {
    let s = Running::start(ClientAuth::Optional).await;
    let cut = CancellationToken::new();
    let proxy = cutting_proxy(s.addr, cut.clone()).await;
    let config = client_config(s.ca_pem(), None).unwrap();
    let mut c = Client::connect(&proxy.to_string(), "localhost", config.clone())
        .await
        .unwrap();
    assert_eq!(c.request("WHOAMI").await.unwrap(), "you are anonymous");
    cut.cancel();
    let e = c.request("WHOAMI").await.unwrap_err();
    assert_eq!(e.kind(), ErrorKind::UnexpectedEof, "{e}");

    // The server's own goodbye, in contrast, is a clean end.
    let mut c = Client::connect(&s.addr.to_string(), "localhost", config)
        .await
        .unwrap();
    assert_eq!(c.request("QUIT").await.unwrap(), "BYE");
    assert_eq!(
        c.request("WHOAMI").await.unwrap_err().kind(),
        ErrorKind::ConnectionAborted
    );
}

#[tokio::test]
async fn silent_and_confused_clients_do_not_block_others() {
    let s = Running::start(ClientAuth::Optional).await;
    let start = Instant::now();
    let _silent = TcpStream::connect(s.addr).await.unwrap();
    // Plain text where a ClientHello is expected: a TLS alert, and goodbye.
    let mut plain = TcpStream::connect(s.addr).await.unwrap();
    plain.write_all(b"GET / HTTP/1.1\r\n\r\n").await.unwrap();
    let mut reply = Vec::new();
    plain.read_to_end(&mut reply).await.unwrap();
    assert_eq!(
        reply.first(),
        Some(&21),
        "21 is the alert record: {reply:?}"
    );

    assert!(s.connect("localhost", s.ca_pem(), None).await.is_ok());
    assert!(
        start.elapsed() < Duration::from_secs(4),
        "somebody waited for the handshake timeout"
    );
}
