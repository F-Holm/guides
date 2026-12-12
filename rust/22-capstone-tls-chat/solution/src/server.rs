//! The server: an accept loop, a task for each connection, and one task
//! that owns the [`Hub`].

use std::collections::HashMap;
use std::io;
use std::net::SocketAddr;
use std::sync::Arc;
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::Duration;

use futures_util::SinkExt;
use tokio::io::{AsyncReadExt, ReadHalf, WriteHalf, split};
use tokio::net::{TcpListener, TcpStream, ToSocketAddrs};
use tokio::sync::{Semaphore, mpsc, oneshot};
use tokio::time::{sleep, timeout};
use tokio_rustls::TlsAcceptor;
use tokio_rustls::rustls::ServerConfig;
use tokio_rustls::server::TlsStream;
use tokio_stream::StreamExt;
use tokio_util::codec::{FramedRead, FramedWrite, LinesCodec};
use tokio_util::sync::CancellationToken;
use tokio_util::task::TaskTracker;
use tracing::{Instrument, info, info_span, warn};

use crate::hub::{Action, Hub, Id, valid_name};
use crate::outbox::{self, Outbox, Pending};
use crate::tls::common_name;

#[derive(Debug, Clone)]
pub struct Options {
    pub max_connections: usize,
    pub handshake_timeout: Duration,
    /// A user who sends nothing for this long is disconnected.
    pub idle_timeout: Duration,
    pub write_timeout: Duration,
    /// Bytes waiting for one client before it counts as too slow.
    pub max_queue: usize,
}

impl Default for Options {
    fn default() -> Options {
        Options {
            max_connections: 10_000,
            handshake_timeout: Duration::from_secs(10),
            idle_timeout: Duration::from_secs(3600),
            write_timeout: Duration::from_secs(10),
            max_queue: 256 * 1024,
        }
    }
}

/// Longer lines end the connection. The hub has its own, smaller limit,
/// with a friendlier answer.
const MAX_LINE: usize = 16 * 1024;
/// How long the whole shutdown may take.
const SHUTDOWN_DEADLINE: Duration = Duration::from_secs(5);

#[derive(Debug, Default)]
struct Counters {
    connections: AtomicU64,
    logins: AtomicU64,
    too_slow: AtomicU64,
    lines: AtomicU64,
}

/// What happened while the server ran.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Totals {
    pub connections: u64,
    pub logins: u64,
    pub too_slow: u64,
    pub lines: u64,
}

/// What the sessions tell the hub's task.
enum Event {
    Login {
        id: Id,
        name: String,
        outbox: Outbox,
        accepted: oneshot::Sender<bool>,
    },
    Line {
        id: Id,
        line: String,
    },
    Logout {
        id: Id,
    },
}

/// What every session needs.
struct Context {
    acceptor: TlsAcceptor,
    options: Options,
    events: mpsc::Sender<Event>,
}

pub struct Server {
    listener: TcpListener,
    config: Arc<ServerConfig>,
    options: Options,
}

impl Server {
    pub async fn bind(
        addr: impl ToSocketAddrs,
        config: Arc<ServerConfig>,
        options: Options,
    ) -> io::Result<Server> {
        Ok(Server {
            listener: TcpListener::bind(addr).await?,
            config,
            options,
        })
    }

    pub fn local_addr(&self) -> io::Result<SocketAddr> {
        self.listener.local_addr()
    }

    /// Serves until `shutdown` is cancelled, and then says goodbye.
    pub async fn run(self, shutdown: CancellationToken) -> Totals {
        let counters = Arc::new(Counters::default());
        // Bounded: if the hub falls behind, readers wait, then the clients'
        // TCP windows fill, and the flood stops at its source.
        let (events, inbox) = mpsc::channel(1024);
        let tracker = TaskTracker::new();
        tracker.spawn(hub_task(inbox, Arc::clone(&counters), shutdown.clone()));

        let permits = Arc::new(Semaphore::new(self.options.max_connections));
        let context = Arc::new(Context {
            acceptor: TlsAcceptor::from(self.config),
            options: self.options,
            events,
        });
        loop {
            // A permit first: at the limit, new clients wait in the
            // listen queue instead of being accepted.
            let accepted = async {
                let permit = Arc::clone(&permits)
                    .acquire_owned()
                    .await
                    .expect("never closed");
                (permit, self.listener.accept().await)
            };
            let (permit, accepted) = tokio::select! {
                () = shutdown.cancelled() => break,
                accepted = accepted => accepted,
            };
            let (tcp, peer) = match accepted {
                Ok(accepted) => accepted,
                Err(e) => {
                    warn!("accept: {e}"); // for example, too many open files
                    sleep(Duration::from_millis(100)).await;
                    continue;
                }
            };
            let id = counters.connections.fetch_add(1, Ordering::Relaxed) + 1;
            let (context, shutdown) = (Arc::clone(&context), shutdown.clone());
            tracker.spawn(
                async move {
                    let end = session(tcp, id, &context, shutdown).await;
                    info!("disconnected: {end}");
                    drop(permit);
                }
                .instrument(info_span!("session", id, %peer)),
            );
        }
        tracker.close();
        if timeout(SHUTDOWN_DEADLINE, tracker.wait()).await.is_err() {
            warn!("{} task(s) did not end in time", tracker.len());
        }
        let get = |n: &AtomicU64| n.load(Ordering::Relaxed);
        Totals {
            connections: get(&counters.connections),
            logins: get(&counters.logins),
            too_slow: get(&counters.too_slow),
            lines: get(&counters.lines),
        }
    }
}

/// The only owner of the hub, so there is no lock. It never waits for a
/// client: the only `await` is for the next event.
async fn hub_task(
    mut inbox: mpsc::Receiver<Event>,
    counters: Arc<Counters>,
    shutdown: CancellationToken,
) {
    let mut hub = Hub::default();
    let mut outboxes: HashMap<Id, Outbox> = HashMap::new();
    loop {
        let event = tokio::select! {
            () = shutdown.cancelled() => break,
            event = inbox.recv() => match event {
                Some(event) => event,
                None => break,
            },
        };
        match event {
            Event::Login {
                id,
                name,
                outbox,
                accepted,
            } => {
                let ok = hub.login(id, &name);
                if ok {
                    counters.logins.fetch_add(1, Ordering::Relaxed);
                    outboxes.insert(id, outbox);
                }
                let _ = accepted.send(ok);
            }
            Event::Line { id, line } => {
                counters.lines.fetch_add(1, Ordering::Relaxed);
                if hub.handle(id, &line) == Action::Quit {
                    route(&mut hub, &mut outboxes, &counters); // "* bye"
                    hub.logout(id);
                    outboxes.remove(&id);
                }
            }
            Event::Logout { id } => {
                hub.logout(id);
                // The session's writer ends when this queue is empty.
                outboxes.remove(&id);
            }
        }
        route(&mut hub, &mut outboxes, &counters);
    }
    hub.announce("* server shutting down");
    route(&mut hub, &mut outboxes, &counters);
    // Dropping the outboxes ends every session, after its last line.
}

/// Moves the hub's output to the outboxes. Removing a slow client causes
/// more output ("* bob left"), which the same loop delivers.
fn route(hub: &mut Hub, outboxes: &mut HashMap<Id, Outbox>, counters: &Counters) {
    while let Some((id, line)) = hub.next_output() {
        if outboxes.get(&id).is_some_and(|outbox| !outbox.push(line)) {
            counters.too_slow.fetch_add(1, Ordering::Relaxed);
            outboxes.remove(&id);
            hub.logout(id);
        }
    }
}

type Reader = FramedRead<ReadHalf<TlsStream<TcpStream>>, LinesCodec>;
type Writer = FramedWrite<WriteHalf<TlsStream<TcpStream>>, LinesCodec>;

/// One connection, from the handshake to the end. Returns why it ended.
async fn session(tcp: TcpStream, id: Id, context: &Context, shutdown: CancellationToken) -> String {
    let options = &context.options;
    // Chat lines are small, and should leave at once.
    let _ = tcp.set_nodelay(true);
    let handshake = tokio::select! {
        () = shutdown.cancelled() => return "shutdown during the handshake".into(),
        handshake = timeout(options.handshake_timeout, context.acceptor.accept(tcp)) => handshake,
    };
    let tls = match handshake {
        Ok(Ok(tls)) => tls,
        Ok(Err(e)) => return format!("handshake failed: {e}"),
        Err(_) => return "handshake timeout".into(),
    };
    let name = tls
        .get_ref()
        .1
        .peer_certificates()
        .and_then(|certs| common_name(&certs[0]))
        .unwrap_or_default();
    let (reader, writer) = split(tls);
    let mut reader = FramedRead::new(reader, LinesCodec::new_with_max_length(MAX_LINE));
    let mut writer = FramedWrite::new(writer, LinesCodec::new());

    let refusal = if !valid_name(&name) {
        Some(format!("! invalid user name in the certificate: {name:?}"))
    } else {
        let (outbox, mut pending) = outbox::channel(options.max_queue);
        let (accepted, answer) = oneshot::channel();
        let login = Event::Login {
            id,
            name: name.clone(),
            outbox,
            accepted,
        };
        if context.events.send(login).await.is_err() {
            Some("* server shutting down".into())
        } else {
            match answer.await {
                Ok(true) => {
                    info!("{name} logged in");
                    return conversation(id, &mut reader, &mut writer, &mut pending, context).await;
                }
                Ok(false) => Some(format!("! {name} is already connected")),
                Err(_) => Some("* server shutting down".into()),
            }
        }
    };
    let refusal = refusal.expect("returned above if accepted");
    let _ = timeout(options.write_timeout, writer.send(&refusal)).await;
    goodbye(&mut reader, &mut writer, options).await;
    format!("refused: {refusal}")
}

/// Reads and writes at the same time, until one of them ends.
async fn conversation(
    id: Id,
    reader: &mut Reader,
    writer: &mut Writer,
    pending: &mut Pending,
    context: &Context,
) -> String {
    let options = &context.options;
    let overflow = pending.overflow();
    let end = {
        let writing = write_lines(writer, pending, options);
        tokio::pin!(writing);
        tokio::select! {
            // It does not read, so there is nobody to say goodbye to.
            () = overflow.cancelled() => return "too slow".into(),
            // The hub ended the session (/quit, shutdown), or the write failed.
            result = &mut writing => result.map_or_else(|e| e, |()| "closed by the server".into()),
            end = read_lines(reader, id, context) => {
                // The hub drops our outbox, and then the writer finishes.
                let _ = context.events.send(Event::Logout { id }).await;
                let _ = writing.await;
                end
            }
        }
    };
    // In case the writer failed first. The hub ignores it otherwise.
    let _ = context.events.send(Event::Logout { id }).await;
    goodbye(reader, writer, options).await;
    end
}

async fn read_lines(reader: &mut Reader, id: Id, context: &Context) -> String {
    loop {
        let line = match timeout(context.options.idle_timeout, reader.next()).await {
            Ok(Some(Ok(line))) => line,
            Ok(Some(Err(e))) => return e.to_string(),
            Ok(None) => return "closed by the client".into(),
            Err(_) => return "idle timeout".into(),
        };
        if context.events.send(Event::Line { id, line }).await.is_err() {
            // The hub's task has ended: it is a shutdown. Let the writer
            // finish with the last lines.
            return std::future::pending().await;
        }
    }
}

async fn write_lines(
    writer: &mut Writer,
    pending: &mut Pending,
    options: &Options,
) -> Result<(), String> {
    while let Some(line) = pending.next().await {
        let write = async {
            writer.feed(line).await?;
            // Flush only when there is nothing else to write: many small
            // lines then share TLS records and system calls.
            if pending.is_empty() {
                SinkExt::<Arc<str>>::flush(writer).await
            } else {
                Ok(())
            }
        };
        match timeout(options.write_timeout, write).await {
            Ok(Ok(())) => {}
            Ok(Err(e)) => return Err(e.to_string()),
            Err(_) => return Err("write timeout".into()),
        }
    }
    Ok(())
}

/// Sends close_notify, and then reads what the client may still be sending.
/// Closing with unread data would reset the connection, and the client
/// could lose our last lines.
async fn goodbye(reader: &mut Reader, writer: &mut Writer, options: &Options) {
    if let Ok(Ok(())) = timeout(options.write_timeout, SinkExt::<&str>::close(writer)).await {
        let mut sink = [0; 4096];
        let drain = async { while matches!(reader.get_mut().read(&mut sink).await, Ok(1..)) {} };
        let _ = timeout(Duration::from_secs(1), drain).await;
    }
}
