use std::time::Duration;

use futures_util::SinkExt;
use pubsub::{Config, Server, Snapshot};
use tokio::net::TcpStream;
use tokio::task::JoinHandle;
use tokio::time::timeout;
use tokio_stream::StreamExt;
use tokio_util::codec::{Framed, LinesCodec};
use tokio_util::sync::CancellationToken;

const T: Duration = Duration::from_secs(5);

struct Running {
    addr: std::net::SocketAddr,
    shutdown: CancellationToken,
    task: JoinHandle<Snapshot>,
}

async fn start(config: Config) -> Running {
    let server = Server::bind("127.0.0.1:0", config).await.unwrap();
    let addr = server.local_addr().unwrap();
    let shutdown = CancellationToken::new();
    let task = tokio::spawn(server.run(shutdown.clone()));
    Running {
        addr,
        shutdown,
        task,
    }
}

struct Client(Framed<TcpStream, LinesCodec>);

impl Client {
    async fn connect(addr: std::net::SocketAddr) -> Client {
        Client(Framed::new(
            TcpStream::connect(addr).await.unwrap(),
            LinesCodec::new(),
        ))
    }
    async fn send(&mut self, line: &str) {
        self.0.send(line).await.unwrap();
    }
    /// The next line, or None at end-of-file. Fails the test after 5 s.
    async fn line(&mut self) -> Option<String> {
        timeout(T, self.0.next())
            .await
            .expect("no line within 5 s")
            .map(|l| l.unwrap())
    }
    async fn ask(&mut self, line: &str) -> String {
        self.send(line).await;
        self.line().await.unwrap()
    }
}

#[tokio::test]
async fn publish_and_subscribe() {
    let s = start(Config::default()).await;
    let mut alice = Client::connect(s.addr).await;
    let mut bob = Client::connect(s.addr).await;
    let mut carol = Client::connect(s.addr).await;
    assert_eq!(alice.ask("SUB news").await, "OK subscribed news");
    assert_eq!(bob.ask("SUB news").await, "OK subscribed news");
    assert_eq!(bob.ask("SUB sport").await, "OK subscribed sport");
    assert_eq!(carol.ask("TOPICS").await, "TOPICS news:2 sport:1");

    assert_eq!(
        carol.ask("PUB news rain tomorrow").await,
        "OK delivered to 2"
    );
    assert_eq!(alice.line().await.unwrap(), "MSG news rain tomorrow");
    assert_eq!(bob.line().await.unwrap(), "MSG news rain tomorrow");

    assert_eq!(bob.ask("UNSUB news").await, "OK unsubscribed news");
    assert_eq!(carol.ask("PUB news sun").await, "OK delivered to 1");
    assert_eq!(carol.ask("PUB sport 2-1").await, "OK delivered to 1");
    assert_eq!(bob.line().await.unwrap(), "MSG sport 2-1"); // not "sun"
    assert_eq!(alice.line().await.unwrap(), "MSG news sun");

    assert_eq!(
        alice.ask("SUB news").await,
        "ERR already subscribed to news"
    );
    assert_eq!(alice.ask("FETCH news").await, "ERR unknown command FETCH");
    assert_eq!(alice.ask("PING").await, "PONG");
    assert_eq!(alice.ask("QUIT").await, "BYE");
    assert_eq!(alice.line().await, None);
    s.shutdown.cancel();
    let stats = s.task.await.unwrap();
    assert_eq!(
        (
            stats.connections,
            stats.active,
            stats.published,
            stats.delivered
        ),
        (3, 0, 3, 4)
    );
}

#[tokio::test]
async fn slow_subscribers_are_told_what_they_missed() {
    let s = start(Config {
        channel_capacity: 4,
        ..Config::default()
    })
    .await;
    let mut slow = Client::connect(s.addr).await;
    let mut publisher = Client::connect(s.addr).await;
    assert_eq!(slow.ask("SUB ticks").await, "OK subscribed ticks");
    for i in 0..20 {
        assert_eq!(
            publisher.ask(&format!("PUB ticks {i}")).await,
            "OK delivered to 1"
        );
    }
    // The connection task may forward a few messages before the burst
    // overtakes it; then it lags, and resumes with the last 4.
    let mut got = Vec::new();
    loop {
        let line = slow.line().await.unwrap();
        let last = line == "MSG ticks 19";
        got.push(line);
        if last {
            break;
        }
    }
    let lagged: Vec<&String> = got
        .iter()
        .filter(|l| l.starts_with("LAGGED ticks "))
        .collect();
    let messages = got.len() - lagged.len();
    let skipped: usize = lagged
        .iter()
        .map(|l| l.rsplit(' ').next().unwrap().parse::<usize>().unwrap())
        .sum();
    assert_eq!(messages + skipped, 20, "{got:?}");
    assert!(
        got.ends_with(&[
            "MSG ticks 16".into(),
            "MSG ticks 17".into(),
            "MSG ticks 18".into(),
            "MSG ticks 19".into()
        ]) || skipped == 0,
        "{got:?}"
    );
    s.shutdown.cancel();
}

#[tokio::test]
async fn limits_and_timeouts() {
    let s = start(Config {
        max_connections: 2,
        idle_timeout: Duration::from_millis(300),
        max_line: 16,
        ..Config::default()
    })
    .await;
    let mut a = Client::connect(s.addr).await;
    let mut b = Client::connect(s.addr).await;
    assert_eq!(a.ask("PING").await, "PONG");
    assert_eq!(b.ask("PING").await, "PONG");
    let mut c = Client::connect(s.addr).await;
    assert_eq!(c.ask("PING").await, "ERR server busy");
    assert_eq!(c.line().await, None);

    assert_eq!(
        a.ask("PUB t this line is far too long").await,
        "ERR line too long"
    );
    assert_eq!(a.line().await, None);

    // b says nothing more: the idle timeout ends it.
    assert_eq!(b.line().await.unwrap(), "BYE idle timeout");
    assert_eq!(b.line().await, None);
    s.shutdown.cancel();
}

#[tokio::test]
async fn shutdown_says_goodbye_to_everyone() {
    let s = start(Config::default()).await;
    let mut clients = Vec::new();
    for _ in 0..50 {
        let mut c = Client::connect(s.addr).await;
        assert_eq!(c.ask("SUB all").await, "OK subscribed all");
        clients.push(c);
    }
    s.shutdown.cancel();
    for c in &mut clients {
        assert_eq!(c.line().await.unwrap(), "BYE server shutting down");
        assert_eq!(c.line().await, None);
    }
    let stats = timeout(T, s.task).await.unwrap().unwrap();
    assert_eq!((stats.connections, stats.active), (50, 0));
}

#[tokio::test]
async fn a_client_that_never_reads_is_dropped() {
    let s = start(Config {
        write_timeout: Duration::from_millis(300),
        ..Config::default()
    })
    .await;
    // A small receive buffer, so that it fills up quickly.
    let socket = tokio::net::TcpSocket::new_v4().unwrap();
    socket.set_recv_buffer_size(4096).unwrap();
    let mut stuck = Client(Framed::new(
        socket.connect(s.addr).await.unwrap(),
        LinesCodec::new(),
    ));
    assert_eq!(stuck.ask("SUB firehose").await, "OK subscribed firehose");
    let mut publisher = Client::connect(s.addr).await;
    // The server's socket send buffer (megabytes, tuned by the kernel) has
    // to fill up before `send` blocks: publish as fast as possible.
    let big = "x".repeat(3000);
    let deadline = tokio::time::Instant::now() + T;
    loop {
        let reply = publisher.ask(&format!("PUB firehose {big}")).await;
        if reply == "OK delivered to 0" {
            break; // the server dropped the stuck subscriber
        }
        assert!(
            tokio::time::Instant::now() < deadline,
            "the stuck client was never dropped"
        );
    }
    let stats = {
        s.shutdown.cancel();
        s.task.await.unwrap()
    };
    assert_eq!(stats.active, 0);
}
