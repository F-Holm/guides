//! The server: one thread per connection, a shared store behind a Mutex.

use std::collections::{BTreeMap, HashMap};
use std::io::{self, BufReader, BufWriter, Read, Write};
use std::net::{Shutdown, SocketAddr, TcpListener, TcpStream, ToSocketAddrs};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::thread::{self, JoinHandle};
use std::time::Duration;

use crate::proto::{Frame, read_frame, write_frame};

#[derive(Debug, Clone)]
pub struct Config {
    /// More simultaneous connections than this are refused with an error frame.
    pub max_connections: usize,
    /// A connection that sends nothing for this long is closed.
    pub idle_timeout: Duration,
    /// Log connections to stderr.
    pub verbose: bool,
}

impl Default for Config {
    fn default() -> Self {
        Config {
            max_connections: 64,
            idle_timeout: Duration::from_secs(30),
            verbose: false,
        }
    }
}

#[derive(Default)]
struct Store {
    next_id: u64,
    pastes: BTreeMap<u64, Vec<u8>>,
}

/// State shared by the accept loop, every connection thread and the handles.
struct Shared {
    config: Config,
    addr: SocketAddr,
    store: Mutex<Store>,
    /// A clone of every open connection, so that `shutdown` can close them.
    connections: Mutex<HashMap<u64, TcpStream>>,
    next_connection: AtomicU64,
    stopping: AtomicBool,
    served: AtomicU64,
}

pub struct Server {
    listener: TcpListener,
    shared: Arc<Shared>,
}

/// Controls a running server from another thread.
#[derive(Clone)]
pub struct Handle {
    shared: Arc<Shared>,
}

impl Server {
    /// Binds the listening socket. Port 0 picks a free port: see `local_addr`.
    pub fn bind(addr: impl ToSocketAddrs, config: Config) -> io::Result<Server> {
        let listener = TcpListener::bind(addr)?;
        let shared = Arc::new(Shared {
            config,
            addr: listener.local_addr()?,
            store: Mutex::default(),
            connections: Mutex::default(),
            next_connection: AtomicU64::new(1),
            stopping: AtomicBool::new(false),
            served: AtomicU64::new(0),
        });
        Ok(Server { listener, shared })
    }

    pub fn local_addr(&self) -> SocketAddr {
        self.shared.addr
    }

    pub fn handle(&self) -> Handle {
        Handle {
            shared: Arc::clone(&self.shared),
        }
    }

    /// Accepts connections until `Handle::shutdown`, then waits for every
    /// connection thread. Returns the number of requests served.
    pub fn run(self) -> io::Result<u64> {
        let mut threads: Vec<JoinHandle<()>> = Vec::new();
        for stream in self.listener.incoming() {
            if self.shared.stopping.load(Ordering::SeqCst) {
                break; // the connection that woke us up is dropped (closed)
            }
            let stream = match stream {
                Ok(s) => s,
                // e.g. EMFILE (too many open files): log it and keep going
                Err(e) => {
                    eprintln!("pasted: accept: {e}");
                    continue;
                }
            };
            threads.retain(|t| !t.is_finished());
            if self.shared.connections.lock().unwrap().len() >= self.shared.config.max_connections {
                // In a thread of its own: refusing takes up to a second
                // (see `refuse`), and the accept loop must not wait.
                thread::spawn(move || refuse(&stream, "server busy, try again later"));
                continue;
            }
            let id = self.shared.next_connection.fetch_add(1, Ordering::Relaxed);
            self.shared
                .connections
                .lock()
                .unwrap()
                .insert(id, stream.try_clone()?);
            if self.shared.stopping.load(Ordering::SeqCst) {
                // `shutdown` may have walked the registry just before the
                // insert: close this one ourselves.
                let _ = stream.shutdown(Shutdown::Both);
            }
            let shared = Arc::clone(&self.shared);
            // Named threads show up in debuggers, `top -H` and panic messages.
            let thread = thread::Builder::new()
                .name(format!("conn-{id}"))
                .spawn(move || serve_connection(stream, id, &shared))?;
            threads.push(thread);
        }
        for t in threads {
            let _ = t.join();
        }
        Ok(self.shared.served.load(Ordering::SeqCst))
    }
}

impl Handle {
    pub fn local_addr(&self) -> SocketAddr {
        self.shared.addr
    }

    /// Stops accepting, and closes every open connection: their threads are
    /// blocked in `read`, and `shutdown` makes that read return 0 at once.
    pub fn shutdown(&self) {
        if self.shared.stopping.swap(true, Ordering::SeqCst) {
            return;
        }
        for stream in self.shared.connections.lock().unwrap().values() {
            let _ = stream.shutdown(Shutdown::Both);
        }
        // `accept` has no timeout: wake it with a connection of our own.
        let _ = TcpStream::connect(self.shared.addr);
    }
}

/// Sends a last error frame and closes the connection without losing it.
///
/// Simply dropping the socket is not enough. If unread data is waiting in
/// our receive buffer when we close, or arrives afterwards (the client's
/// next request), our kernel answers with a TCP reset (RST). The peer's
/// kernel then throws away everything it had received but not yet given to
/// the application, including our error frame, and its `read` fails with
/// "Connection reset by peer". So: send the frame, close our sending side
/// (the peer sees end-of-file after the frame), and read and discard
/// whatever the peer still sends, for a short while, before closing.
fn refuse(stream: &TcpStream, message: &str) {
    let mut s = stream;
    if write_frame(&mut s, &Frame::Error(message.into())).is_err() {
        return;
    }
    let _ = stream.shutdown(Shutdown::Write);
    let _ = stream.set_read_timeout(Some(Duration::from_secs(1)));
    let _ = io::copy(&mut s.take(64 * 1024), &mut io::sink());
}

/// Removes a connection from the registry however its thread ends, panics
/// included.
struct Registered<'a> {
    shared: &'a Shared,
    id: u64,
}

impl Drop for Registered<'_> {
    fn drop(&mut self) {
        self.shared.connections.lock().unwrap().remove(&self.id);
    }
}

fn serve_connection(stream: TcpStream, id: u64, shared: &Shared) {
    let _registered = Registered { shared, id };
    let peer = stream
        .peer_addr()
        .map_or_else(|_| "?".to_string(), |a| a.to_string());
    let log = |msg: &str| {
        if shared.config.verbose {
            eprintln!("pasted: [{id}] {peer}: {msg}");
        }
    };
    log("connected");
    let result = (|| -> io::Result<u64> {
        stream.set_read_timeout(Some(shared.config.idle_timeout))?;
        stream.set_nodelay(true)?; // small responses: send them now, no Nagle delay
        let mut reader = BufReader::new(stream.try_clone()?);
        let mut writer = BufWriter::new(&stream);
        let mut requests = 0;
        loop {
            let request = match read_frame(&mut reader) {
                Ok(Some(frame)) => frame,
                Ok(None) => return Ok(requests), // the client closed the connection
                Err(e)
                    if matches!(
                        e.kind(),
                        io::ErrorKind::WouldBlock | io::ErrorKind::TimedOut
                    ) =>
                {
                    writer.flush()?;
                    refuse(&stream, "idle timeout");
                    return Err(io::Error::new(io::ErrorKind::TimedOut, "idle timeout"));
                }
                Err(e) if e.kind() == io::ErrorKind::InvalidData => {
                    // A protocol error: say why, then hang up. After a bad
                    // frame we cannot know where the next one would start.
                    writer.flush()?;
                    refuse(&stream, &e.to_string());
                    return Err(e);
                }
                Err(e) => return Err(e),
            };
            let response = handle(request, &shared.store);
            write_frame(&mut writer, &response)?;
            writer.flush()?;
            requests += 1;
            shared.served.fetch_add(1, Ordering::SeqCst);
        }
    })();
    match result {
        Ok(n) => log(&format!("closed after {n} request(s)")),
        Err(e) => log(&format!("closed: {e}")),
    }
}

fn handle(request: Frame, store: &Mutex<Store>) -> Frame {
    let mut store = store.lock().unwrap();
    match request {
        Frame::Put(data) => {
            store.next_id += 1;
            let id = store.next_id;
            store.pastes.insert(id, data);
            Frame::Created(id)
        }
        Frame::Get(id) => match store.pastes.get(&id) {
            Some(data) => Frame::Data(data.clone()),
            None => Frame::Error(format!("no paste {id}")),
        },
        Frame::List => Frame::Ids(store.pastes.keys().copied().collect()),
        other => Frame::Error(format!("not a request: {other:?}")),
    }
}
