//! `cargo run --release --example load -- CLIENTS MESSAGES [THREADS]`
//!
//! Starts a server in this process, fills one room, and measures how long
//! each line takes to reach everyone. The speakers take turns, each waiting
//! for its own line, so the latency is not that of a queue that we filled.
use std::path::Path;
use std::time::{Duration, Instant};

use futures_util::SinkExt;
use tls_chat::server::{Options, Server};
use tls_chat::tls::{client_config, server_config};
use tokio::net::TcpStream;
use tokio_rustls::TlsConnector;
use tokio_rustls::client::TlsStream;
use tokio_rustls::rustls::pki_types::ServerName;
use tokio_stream::StreamExt;
use tokio_util::codec::{Framed, LinesCodec};
use tokio_util::sync::CancellationToken;

#[path = "../tests/common/pki.rs"]
mod pki;

type Client = Framed<TlsStream<TcpStream>, LinesCodec>;

const SPEAKERS: usize = 8;

/// Reads until everyone's lines have arrived. A speaker also sends, one
/// line at a time. Returns the delay of each line.
async fn participate(
    mut client: Client,
    me: String,
    mut to_send: usize,
    total: usize,
    start: Instant,
) -> Vec<Duration> {
    let stamp = || start.elapsed().as_nanos().to_string();
    let mut delays = Vec::with_capacity(total);
    if to_send > 0 {
        client.send(stamp()).await.unwrap();
    }
    while delays.len() < total {
        let line = client.next().await.expect("disconnected").unwrap();
        let Some((name, sent)) = line.strip_prefix('<').and_then(|l| l.split_once("> ")) else {
            continue;
        };
        delays.push(start.elapsed() - Duration::from_nanos(sent.parse().unwrap()));
        if to_send > 0 && name == me {
            to_send -= 1;
            if to_send > 0 {
                client.send(stamp()).await.unwrap();
            }
        }
    }
    delays
}

fn main() {
    let args: Vec<usize> = std::env::args()
        .skip(1)
        .map(|a| a.parse().expect("a number"))
        .collect();
    let (clients, messages, threads) = match args[..] {
        [clients, messages] => (clients, messages, 4),
        [clients, messages, threads] => (clients, messages, threads),
        _ => panic!("usage: load CLIENTS MESSAGES [SERVER_THREADS]"),
    };
    let names: Vec<String> = (0..clients).map(|i| format!("u{i}")).collect();
    let dir = std::env::temp_dir().join(format!("chat-load-{}", std::process::id()));
    pki::create(&dir, &names.iter().map(String::as_str).collect::<Vec<_>>()).unwrap();

    // Two runtimes: the server gets exactly the threads that we measure.
    let runtime = |n| {
        tokio::runtime::Builder::new_multi_thread()
            .worker_threads(n)
            .enable_all()
            .build()
            .unwrap()
    };
    let (server, users) = (runtime(threads), runtime(6));
    let shutdown = CancellationToken::new();
    let file = |name: &str| dir.join(name);
    let config = server_config(&file("server.pem"), &file("server.key"), &file("ca.pem")).unwrap();
    let chat = server
        .block_on(Server::bind("127.0.0.1:0", config, Options::default()))
        .unwrap();
    let addr = chat.local_addr().unwrap();
    let chat = server.spawn(chat.run(shutdown.clone()));

    users.block_on(async {
        let start = Instant::now();
        let mut connected = Vec::new();
        for name in &names {
            let client = connect(&dir, name, addr).await;
            connected.push(client);
        }
        println!("{clients} clients connected in {:.2} s", start.elapsed().as_secs_f64());

        let speakers = SPEAKERS.min(clients);
        let total = speakers * (messages / speakers);
        let start = Instant::now();
        let tasks: Vec<_> = connected
            .into_iter()
            .zip(names)
            .enumerate()
            .map(|(i, (client, name))| {
                let to_send = if i < speakers { total / speakers } else { 0 };
                tokio::spawn(participate(client, name, to_send, total, start))
            })
            .collect();
        let mut delays = Vec::new();
        for task in tasks {
            delays.append(&mut task.await.unwrap());
        }
        let seconds = start.elapsed().as_secs_f64();
        delays.sort();
        let percentile = |p: usize| delays[(delays.len() - 1) * p / 100];
        println!(
            "{total} lines to {clients} clients: {:.0} deliveries/s, latency p50 {:.2?}, p99 {:.2?}",
            delays.len() as f64 / seconds,
            percentile(50),
            percentile(99)
        );
    });
    shutdown.cancel();
    println!("{:?}", server.block_on(chat).unwrap());
    std::fs::remove_dir_all(dir).unwrap();
}

async fn connect(dir: &Path, name: &str, addr: std::net::SocketAddr) -> Client {
    let file = |extension: &str| dir.join(format!("{name}.{extension}"));
    let config = client_config(&dir.join("ca.pem"), &file("pem"), &file("key")).unwrap();
    let tcp = TcpStream::connect(addr).await.unwrap();
    tcp.set_nodelay(true).unwrap();
    let tls = TlsConnector::from(config)
        .connect(ServerName::try_from("localhost").unwrap(), tcp)
        .await
        .unwrap();
    let mut client = Framed::new(tls, LinesCodec::new());
    client.next().await.expect("refused").unwrap(); // the welcome
    client
}
