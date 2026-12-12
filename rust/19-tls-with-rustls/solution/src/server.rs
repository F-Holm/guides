//! The notes server.

use std::collections::HashMap;
use std::io;
use std::net::SocketAddr;
use std::sync::{Arc, Mutex};
use std::time::Duration;

use futures_util::SinkExt;
use tokio::net::{TcpListener, TcpStream, ToSocketAddrs};
use tokio::time::timeout;
use tokio_rustls::TlsAcceptor;
use tokio_rustls::rustls::ServerConfig;
use tokio_rustls::server::TlsStream;
use tokio_stream::StreamExt;
use tokio_util::codec::{Framed, LinesCodec};
use tokio_util::sync::CancellationToken;
use tokio_util::task::TaskTracker;
use tracing::{info, warn};

use crate::tls::common_name;

/// A client that connects and sends nothing must not hold a task forever.
const HANDSHAKE_TIMEOUT: Duration = Duration::from_secs(5);
const IDLE_TIMEOUT: Duration = Duration::from_secs(60);
const MAX_LINE: usize = 4096;

/// One note for each identity.
type Notes = Arc<Mutex<HashMap<String, String>>>;

pub struct Server {
    listener: TcpListener,
    acceptor: TlsAcceptor,
    notes: Notes,
}

impl Server {
    pub async fn bind(addr: impl ToSocketAddrs, config: Arc<ServerConfig>) -> io::Result<Server> {
        let listener = TcpListener::bind(addr).await?;
        Ok(Server {
            listener,
            acceptor: TlsAcceptor::from(config),
            notes: Notes::default(),
        })
    }

    pub fn local_addr(&self) -> io::Result<SocketAddr> {
        self.listener.local_addr()
    }

    pub async fn run(self, shutdown: CancellationToken) {
        let tracker = TaskTracker::new();
        loop {
            let (tcp, peer) = tokio::select! {
                () = shutdown.cancelled() => break,
                accepted = self.listener.accept() => match accepted {
                    Ok(accepted) => accepted,
                    Err(e) => {
                        warn!("accept: {e}");
                        tokio::time::sleep(Duration::from_millis(100)).await;
                        continue;
                    }
                },
            };
            let (acceptor, notes, shutdown) = (
                self.acceptor.clone(),
                Arc::clone(&self.notes),
                shutdown.clone(),
            );
            // The handshake belongs in the task: in the accept loop, one
            // slow client would stop everyone else from connecting.
            tracker.spawn(async move {
                if let Err(e) = connection(tcp, peer, acceptor, notes, shutdown).await {
                    warn!(%peer, "{e}");
                }
            });
        }
        tracker.close();
        tracker.wait().await;
    }
}

async fn connection(
    tcp: TcpStream,
    peer: SocketAddr,
    acceptor: TlsAcceptor,
    notes: Notes,
    shutdown: CancellationToken,
) -> Result<(), String> {
    let tls = timeout(HANDSHAKE_TIMEOUT, acceptor.accept(tcp))
        .await
        .map_err(|_| "handshake timeout".to_string())?
        .map_err(|e| format!("handshake: {e}"))?;

    let session = tls.get_ref().1;
    // The chain was verified in the handshake. The leaf comes first.
    let identity = session
        .peer_certificates()
        .and_then(|certs| common_name(&certs[0]));
    info!(
        %peer,
        identity = identity.as_deref().unwrap_or("-"),
        version = ?session.protocol_version().expect("after the handshake"),
        cipher = ?session.negotiated_cipher_suite().expect("after the handshake").suite(),
        "connected"
    );

    let mut lines = Framed::new(tls, LinesCodec::new_with_max_length(MAX_LINE));
    let result = serve(&mut lines, identity.as_deref(), &notes, &shutdown).await;
    // Sends close_notify, so that the client can tell the end from a cut.
    let _ = timeout(Duration::from_secs(1), SinkExt::<String>::close(&mut lines)).await;
    info!(%peer, "disconnected");
    result
}

async fn serve(
    lines: &mut Framed<TlsStream<TcpStream>, LinesCodec>,
    identity: Option<&str>,
    notes: &Notes,
    shutdown: &CancellationToken,
) -> Result<(), String> {
    loop {
        let line = tokio::select! {
            () = shutdown.cancelled() => return Ok(()),
            line = timeout(IDLE_TIMEOUT, lines.next()) => match line {
                Err(_) => return Err("idle timeout".into()),
                Ok(None) => return Ok(()),
                Ok(Some(line)) => line.map_err(|e| e.to_string())?,
            },
        };
        let (reply, quit) = execute(&line, identity, notes);
        lines.send(reply).await.map_err(|e| e.to_string())?;
        if quit {
            return Ok(());
        }
    }
}

fn execute(line: &str, identity: Option<&str>, notes: &Notes) -> (String, bool) {
    let (command, text) = line.split_once(' ').unwrap_or((line, ""));
    let reply = match (command, identity) {
        ("QUIT", _) => return ("BYE".into(), true),
        ("WHOAMI", _) => format!("you are {}", identity.unwrap_or("anonymous")),
        ("SET" | "GET", None) => "ERR a client certificate is required".into(),
        ("SET", Some(name)) => {
            notes
                .lock()
                .unwrap()
                .insert(name.to_string(), text.to_string());
            "OK".into()
        }
        ("GET", Some(name)) => match notes.lock().unwrap().get(name) {
            Some(note) => format!("NOTE {note}"),
            None => "ERR no note".into(),
        },
        _ => "ERR commands: WHOAMI, SET text, GET, QUIT".into(),
    };
    (reply, false)
}
