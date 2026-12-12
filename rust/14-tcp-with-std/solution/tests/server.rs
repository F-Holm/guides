use std::io::{Read, Write};
use std::net::{Shutdown, TcpStream};
use std::thread;
use std::time::{Duration, Instant};

use paste::{Client, Config, Frame, Handle, Server, read_frame, write_frame};

const T: Duration = Duration::from_secs(5);

/// Starts a server on a free port, in a thread.
fn start(config: Config) -> (Handle, thread::JoinHandle<u64>) {
    let server = Server::bind("127.0.0.1:0", config).unwrap();
    let handle = server.handle();
    (handle, thread::spawn(move || server.run().unwrap()))
}

#[test]
fn many_clients_at_once() {
    let (handle, server) = start(Config::default());
    let addr = handle.local_addr();
    let clients: Vec<_> = (0..8)
        .map(|c| {
            thread::spawn(move || {
                let mut client = Client::connect(addr, T).unwrap();
                for i in 0..20 {
                    let text = format!("client {c}, paste {i}");
                    let id = client.put(text.as_bytes()).unwrap();
                    assert_eq!(client.get(id).unwrap(), text.as_bytes());
                }
            })
        })
        .collect();
    for c in clients {
        c.join().unwrap();
    }
    let ids = Client::connect(addr, T).unwrap().list().unwrap();
    assert_eq!(ids, (1..=160).collect::<Vec<u64>>());
    handle.shutdown();
    assert_eq!(server.join().unwrap(), 8 * 20 * 2 + 1);
}

#[test]
fn errors_are_frames_and_the_connection_survives() {
    let (handle, _server) = start(Config::default());
    let mut client = Client::connect(handle.local_addr(), T).unwrap();
    let err = client.get(99).unwrap_err();
    assert_eq!(err.to_string(), "no paste 99");
    assert_eq!(client.put(b"still here").unwrap(), 1);
    handle.shutdown();
}

#[test]
fn garbage_gets_an_error_then_the_connection_closes() {
    let (handle, _server) = start(Config::default());
    let mut raw = TcpStream::connect(handle.local_addr()).unwrap();
    raw.write_all(b"GET / HTTP/1.1\r\nHost: x\r\n\r\n").unwrap();
    assert_eq!(
        read_frame(&mut raw).unwrap(),
        Some(Frame::Error("unknown frame tag 0x47".into()))
    );
    assert_eq!(read_frame(&mut raw).unwrap(), None); // closed by the server
    handle.shutdown();
}

#[test]
fn idle_connections_time_out() {
    let (handle, _server) = start(Config {
        idle_timeout: Duration::from_millis(200),
        ..Config::default()
    });
    let mut raw = TcpStream::connect(handle.local_addr()).unwrap();
    let start = Instant::now();
    assert_eq!(
        read_frame(&mut raw).unwrap(),
        Some(Frame::Error("idle timeout".into()))
    );
    assert!(start.elapsed() >= Duration::from_millis(200));
    assert_eq!(read_frame(&mut raw).unwrap(), None);
    handle.shutdown();
}

#[test]
fn too_many_connections_are_refused() {
    let (handle, _server) = start(Config {
        max_connections: 1,
        ..Config::default()
    });
    let addr = handle.local_addr();
    let mut first = Client::connect(addr, T).unwrap();
    first.list().unwrap(); // registered for sure
    let err = Client::connect(addr, T).unwrap().list().unwrap_err();
    assert_eq!(err.to_string(), "server busy, try again later");
    drop(first);
    // The server notices the close and unregisters it shortly after.
    let deadline = Instant::now() + T;
    loop {
        match Client::connect(addr, T).unwrap().list() {
            Ok(_) => break,
            Err(e) if Instant::now() < deadline => {
                assert_eq!(e.to_string(), "server busy, try again later");
                thread::sleep(Duration::from_millis(10));
            }
            Err(e) => panic!("{e}"),
        }
    }
    handle.shutdown();
}

#[test]
fn pipelining_and_half_close() {
    // Send three requests without waiting, then close our sending side: the
    // server answers all three, sees end-of-file, and closes its side.
    let (handle, _server) = start(Config::default());
    let mut raw = TcpStream::connect(handle.local_addr()).unwrap();
    let mut out = Vec::new();
    write_frame(&mut out, &Frame::Put(b"a".to_vec())).unwrap();
    write_frame(&mut out, &Frame::Put(b"b".to_vec())).unwrap();
    write_frame(&mut out, &Frame::List).unwrap();
    raw.write_all(&out).unwrap();
    raw.shutdown(Shutdown::Write).unwrap();
    let mut all = Vec::new();
    raw.read_to_end(&mut all).unwrap();
    let mut r = all.as_slice();
    assert_eq!(read_frame(&mut r).unwrap(), Some(Frame::Created(1)));
    assert_eq!(read_frame(&mut r).unwrap(), Some(Frame::Created(2)));
    assert_eq!(read_frame(&mut r).unwrap(), Some(Frame::Ids(vec![1, 2])));
    assert_eq!(read_frame(&mut r).unwrap(), None);
    handle.shutdown();
}

#[test]
fn shutdown_closes_idle_connections_at_once() {
    let (handle, server) = start(Config::default()); // idle timeout: 30 s
    let mut client = Client::connect(handle.local_addr(), T).unwrap();
    client.list().unwrap();
    let start = Instant::now();
    handle.shutdown();
    server.join().unwrap();
    assert!(
        start.elapsed() < Duration::from_secs(1),
        "took {:?}",
        start.elapsed()
    );
    let err = client.list().unwrap_err();
    assert!(
        matches!(
            err.kind(),
            std::io::ErrorKind::UnexpectedEof
                | std::io::ErrorKind::ConnectionReset
                | std::io::ErrorKind::BrokenPipe
        ),
        "{err:?}"
    );
}
