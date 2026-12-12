//! cargo run --release --example load -- ADDR SUBSCRIBERS MESSAGES
//! Connects SUBSCRIBERS clients to topic "load", publishes MESSAGES messages
//! from one more client, and measures how long until every subscriber has
//! every message.
use std::time::{Duration, Instant};

use futures_util::SinkExt;
use tokio::net::TcpStream;
use tokio_stream::StreamExt;
use tokio_util::codec::{Framed, LinesCodec};

#[tokio::main]
async fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [addr, subscribers, messages] = args.as_slice() else {
        eprintln!("usage: load ADDR SUBSCRIBERS MESSAGES");
        std::process::exit(2);
    };
    let (subscribers, messages): (usize, usize) =
        (subscribers.parse().unwrap(), messages.parse().unwrap());

    let start = Instant::now();
    let mut clients = Vec::with_capacity(subscribers);
    for _ in 0..subscribers {
        let mut c = Framed::new(TcpStream::connect(addr).await.unwrap(), LinesCodec::new());
        c.send("SUB load").await.unwrap();
        assert_eq!(c.next().await.unwrap().unwrap(), "OK subscribed load");
        clients.push(c);
    }
    println!(
        "{subscribers} subscribers connected in {:?}",
        start.elapsed()
    );
    // A pause to look at the server: ss -tn, /proc/PID/status, tokio-console.
    tokio::time::sleep(Duration::from_secs(2)).await;

    let receivers: Vec<_> = clients
        .into_iter()
        .map(|mut c| {
            tokio::spawn(async move {
                let mut n = 0;
                while n < messages {
                    match tokio::time::timeout(Duration::from_secs(10), c.next()).await {
                        Ok(Some(Ok(line))) if line.starts_with("MSG ") => n += 1,
                        Ok(Some(Ok(line))) => panic!("unexpected: {line}"),
                        other => panic!("subscriber stopped after {n}: {other:?}"),
                    }
                }
            })
        })
        .collect();

    let start = Instant::now();
    let mut publisher = Framed::new(TcpStream::connect(addr).await.unwrap(), LinesCodec::new());
    for i in 0..messages {
        publisher
            .send(format!("PUB load message number {i}"))
            .await
            .unwrap();
        let reply = publisher.next().await.unwrap().unwrap();
        assert_eq!(reply, format!("OK delivered to {subscribers}"));
    }
    for r in receivers {
        r.await.unwrap();
    }
    let elapsed = start.elapsed();
    let total = subscribers * messages;
    println!(
        "{total} deliveries in {:.2} s: {:.0} messages/s",
        elapsed.as_secs_f64(),
        total as f64 / elapsed.as_secs_f64()
    );
}
