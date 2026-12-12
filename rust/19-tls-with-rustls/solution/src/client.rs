//! The notes client.

use std::io;
use std::sync::Arc;

use futures_util::SinkExt;
use tokio::net::TcpStream;
use tokio_rustls::TlsConnector;
use tokio_rustls::client::TlsStream;
use tokio_rustls::rustls::ClientConfig;
use tokio_rustls::rustls::pki_types::ServerName;
use tokio_stream::StreamExt;
use tokio_util::codec::{Framed, LinesCodec, LinesCodecError};

pub struct Client {
    lines: Framed<TlsStream<TcpStream>, LinesCodec>,
}

impl Client {
    /// Connects to `addr`, and requires a certificate valid for `name`.
    pub async fn connect(addr: &str, name: &str, config: Arc<ClientConfig>) -> io::Result<Client> {
        let name = ServerName::try_from(name.to_string())
            .map_err(|e| io::Error::new(io::ErrorKind::InvalidInput, format!("{name}: {e}")))?;
        let tcp = TcpStream::connect(addr).await?;
        let tls = TlsConnector::from(config).connect(name, tcp).await?;
        Ok(Client {
            lines: Framed::new(tls, LinesCodec::new_with_max_length(8192)),
        })
    }

    /// Sends a command and waits for its reply. An `UnexpectedEof` error is
    /// a connection that was cut without TLS's goodbye.
    pub async fn request(&mut self, command: &str) -> io::Result<String> {
        self.lines.send(command).await.map_err(to_io)?;
        match self.lines.next().await {
            Some(line) => line.map_err(to_io),
            None => Err(io::Error::new(
                io::ErrorKind::ConnectionAborted,
                "the server closed the connection",
            )),
        }
    }

    pub async fn close(mut self) -> io::Result<()> {
        SinkExt::<&str>::close(&mut self.lines).await.map_err(to_io)
    }
}

fn to_io(e: LinesCodecError) -> io::Error {
    match e {
        LinesCodecError::Io(e) => e,
        e => io::Error::other(e),
    }
}
