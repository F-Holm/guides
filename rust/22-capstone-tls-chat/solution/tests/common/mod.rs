//! A server in this process, and a client that tests can drive line by line.
#![allow(dead_code)] // each test file uses a part of it

pub mod pki;

use std::net::SocketAddr;
use std::path::PathBuf;
use std::time::Duration;

use futures_util::SinkExt;
use tls_chat::server::{Options, Server, Totals};
use tls_chat::tls::{client_config, server_config};
use tokio::net::TcpSocket;
use tokio::task::JoinHandle;
use tokio_rustls::TlsConnector;
use tokio_rustls::client::TlsStream;
use tokio_rustls::rustls::pki_types::ServerName;
use tokio_stream::StreamExt;
use tokio_util::codec::{Framed, LinesCodec};
use tokio_util::sync::CancellationToken;

/// A directory of certificates, new for each test.
pub fn certificates(test: &str, users: &[&str]) -> PathBuf {
    let dir = PathBuf::from(env!("CARGO_TARGET_TMPDIR")).join(test);
    let _ = std::fs::remove_dir_all(&dir);
    pki::create(&dir, users).unwrap();
    dir
}

pub struct Running {
    pub addr: SocketAddr,
    pub shutdown: CancellationToken,
    certs: PathBuf,
    task: JoinHandle<Totals>,
}

impl Running {
    pub async fn start(test: &str, users: &[&str], options: Options) -> Running {
        let certs = certificates(test, users);
        let config = server_config(
            &certs.join("server.pem"),
            &certs.join("server.key"),
            &certs.join("ca.pem"),
        )
        .unwrap();
        let server = Server::bind("127.0.0.1:0", config, options).await.unwrap();
        let shutdown = CancellationToken::new();
        Running {
            addr: server.local_addr().unwrap(),
            certs,
            shutdown: shutdown.clone(),
            task: tokio::spawn(server.run(shutdown)),
        }
    }

    pub async fn connect(&self, user: &str) -> Client {
        self.connect_with(user, None).await
    }

    /// With a small receive buffer, a client that does not read blocks the
    /// server's writes sooner.
    pub async fn connect_with(&self, user: &str, receive_buffer: Option<u32>) -> Client {
        let file = |extension: &str| self.certs.join(format!("{user}.{extension}"));
        let config = client_config(&self.certs.join("ca.pem"), &file("pem"), &file("key")).unwrap();
        let socket = TcpSocket::new_v4().unwrap();
        if let Some(size) = receive_buffer {
            socket.set_recv_buffer_size(size).unwrap();
        }
        let tcp = socket.connect(self.addr).await.unwrap();
        let name = ServerName::try_from("localhost").unwrap();
        let tls = TlsConnector::from(config).connect(name, tcp).await.unwrap();
        Client {
            lines: Framed::new(tls, LinesCodec::new()),
        }
    }

    /// Connects, and waits for the welcome.
    pub async fn login(&self, user: &str) -> Client {
        let mut client = self.connect(user).await;
        client
            .expect(&format!("* welcome, {user}; you are in #lobby"))
            .await;
        client
    }

    pub async fn stop(self) -> Totals {
        self.shutdown.cancel();
        tokio::time::timeout(Duration::from_secs(10), self.task)
            .await
            .expect("the shutdown hangs")
            .unwrap()
    }
}

pub struct Client {
    lines: Framed<TlsStream<tokio::net::TcpStream>, LinesCodec>,
}

impl Client {
    pub async fn say(&mut self, line: &str) {
        self.lines.send(line).await.unwrap();
    }

    /// The next line, an error, or `None` at a clean end. Every read has a
    /// limit, so that a broken test fails instead of hanging.
    pub async fn next(&mut self) -> Option<Result<String, String>> {
        let next = tokio::time::timeout(Duration::from_secs(5), self.lines.next()).await;
        next.expect("nothing arrived in 5 seconds")
            .map(|line| line.map_err(|e| e.to_string()))
    }

    pub async fn expect(&mut self, line: &str) {
        assert_eq!(self.next().await, Some(Ok(line.to_string())));
    }

    pub async fn expect_end(&mut self) {
        assert_eq!(self.next().await, None);
    }
}
