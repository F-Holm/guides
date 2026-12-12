# 14 · TCP with the standard library

## Goals

- Write servers and clients with `std::net::{TcpListener, TcpStream}`.
- Understand that TCP is a **byte stream**, and design framing: delimiters and length prefixes.
- Use `read_exact`, `write_all`, buffering and `flush` correctly.
- Handle timeouts, half-close, end-of-file and resets.
- Serve many clients with a thread per connection, a connection limit and a clean shutdown.
- Inspect connections with `nc`, `xxd`, `ss` and the debugger.

## Listener and stream

```rust
use std::net::{TcpListener, TcpStream};
use std::io::{Read, Write};

let listener = TcpListener::bind("127.0.0.1:7070")?;    // port 0: let the OS pick (tests)
for stream in listener.incoming() {                     // accept() in a loop
    let mut stream = stream?;
    let mut buf = [0u8; 1024];
    let n = stream.read(&mut buf)?;                     // 0 means the peer closed
    stream.write_all(&buf[..n])?;                       // an echo server
}

let mut client = TcpStream::connect("127.0.0.1:7070")?;
```

- `bind` and `connect` take anything that implements `ToSocketAddrs`: `"host:port"`, `("::1", 7070)`, a `SocketAddr`. A host name may resolve to several addresses (IPv6 and IPv4); `connect` tries each in turn.
- `TcpStream` implements `Read` and `Write`, and so does `&TcpStream`. One thread can read while another writes to the same socket, through `try_clone()` or a shared reference.
- On Unix, `TcpListener::bind` sets `SO_REUSEADDR`, so a restarted server can bind its port again although old connections are still in `TIME-WAIT`.

## TCP is a stream, not messages

The sender's `write`s are not the receiver's `read`s. TCP may split one write across several reads, or merge several writes into one. A single `read` can return **any** number of bytes from 1 to the buffer's size. The protocol must say where each message ends:

| Framing | Example | Read with |
|---------|---------|-----------|
| a delimiter | a line per message (`\n`): SMTP, Redis's inline commands, many chat protocols | `BufRead::read_line`, with a length limit |
| a length prefix | `tag u8, length u32 big-endian, payload`: the exercise; also HTTP/2, Postgres | `read_exact` for the header, then for the payload |
| a fixed size | every message 16 bytes | `read_exact` |

### Lines

```rust
let mut reader = BufReader::new(stream.try_clone()?);
let mut line = String::new();
// `take` limits the line: without it, a client sending no '\n' makes the
// server buffer forever.
let n = (&mut reader).take(8 * 1024).read_line(&mut line)?;
if n == 0 { /* end of file */ }
if !line.ends_with('\n') { /* too long, or the client closed mid-line */ }
```

Lines are easy to type with `nc`, and to debug. But the payload must not contain the delimiter (or it must be escaped), and binary data does not fit.

### Length prefixes

The exercise's frames:

```text
+--------+----------------+-------------------+
| tag u8 | length u32 BE  | payload (length)  |
+--------+----------------+-------------------+
```

```rust
pub fn read_frame(r: &mut impl Read) -> io::Result<Option<Frame>> {
    let mut t = [0u8; 1];
    match r.read_exact(&mut t) {
        Err(e) if e.kind() == io::ErrorKind::UnexpectedEof => return Ok(None), // clean close
        other => other?,
    }
    let mut len = [0u8; 4];
    r.read_exact(&mut len)?;                   // all 4 bytes, however many reads it takes
    let len = u32::from_be_bytes(len);
    if len > MAX_PAYLOAD { return Err(invalid("too large")); }   // BEFORE allocating
    let mut payload = vec![0u8; len as usize];
    r.read_exact(&mut payload)?;
    ...
}
```

- `read_exact` loops until the buffer is full. It fails with `UnexpectedEof` if the stream ends first. `write_all` loops until everything is written.
- **Byte order**: multi-byte numbers on the wire are conventionally big-endian ("network byte order"): `to_be_bytes` and `from_be_bytes`.
- **Limit the length** before allocating. Otherwise one 5-byte message (`01 ff ff ff ff`) makes the server allocate 4 GiB.
- A unit test with a reader that returns **one byte per call** proves that the code does not assume a `read` returns everything at once.

On the wire, as `xxd` shows it: a `GET 1` request, and the response `DATA "hello over tcp\n"`:

```console
$ printf '\x02\x00\x00\x00\x08\x00\x00\x00\x00\x00\x00\x00\x01' | nc -N 127.0.0.1 7070 | xxd
00000000: 8200 0000 0f68 656c 6c6f 206f 7665 7220  .....hello over
00000010: 7463 700a                                tcp.
```

The same request split in two, with a one-second pause in the middle of the length field, gets the same answer: `read_exact` waits for the rest.

## Buffering and `flush`

Each `read` and `write` on a `TcpStream` is a system call. `BufReader` reads in big chunks, and `BufWriter` collects small writes into one:

```rust
let mut reader = BufReader::new(stream.try_clone()?);
let mut writer = BufWriter::new(&stream);
write_frame(&mut writer, &response)?;   // three small writes, into the buffer
writer.flush()?;                        // one send: without this, the client waits forever
```

Forgetting `flush()` is the classic bug: the response sits in the buffer, and both sides wait for each other.

`set_nodelay(true)` disables Nagle's algorithm. With Nagle, the kernel holds back small segments while it waits for an acknowledgement, which adds latency to request-response protocols of small messages.

## End of file, half-close, and resets

- `read` returning `Ok(0)` means the peer closed its sending side: no more data will come.
- `stream.shutdown(Shutdown::Write)` closes **our** sending side only. The peer reads end-of-file, but can still send to us. A client can send all its requests, shut down writing, and read the responses until end-of-file. The exercise's `pipelining_and_half_close` test does exactly that.
- `shutdown(Shutdown::Both)` from another thread makes a `read` blocked on that socket return `Ok(0)` at once. This is how the exercise's server stops idle connections on shutdown.

**Resets.** If a socket is closed while unread data is waiting in its receive buffer, or data arrives after the close, the kernel answers with a TCP RST instead of a normal close. The peer's kernel then **discards whatever it had received but not yet delivered**, and the next `read` fails with `Connection reset by peer`. The exercise's first version hit this. When too many clients connected, the server wrote "server busy" and closed. The client's request then arrived at a closed socket, and the client got:

```
  left: "Connection reset by peer (os error 104)"
 right: "server busy, try again later"
```

The fix is a "lingering close":

1. write the final message;
2. `shutdown(Write)`;
3. read and discard input for a short time;
4. only then close.

HTTP servers do the same.

## Timeouts

Without timeouts, a client that connects and sends nothing holds a thread forever:

```rust
stream.set_read_timeout(Some(Duration::from_secs(30)))?;
match read_frame(&mut reader) {
    Err(e) if matches!(e.kind(), io::ErrorKind::WouldBlock | io::ErrorKind::TimedOut) => {
        // idle for 30 s. On Unix the kind is WouldBlock; on Windows, TimedOut.
    }
    ...
}
TcpStream::connect_timeout(&addr, Duration::from_secs(5))?;   // takes one SocketAddr
```

A timeout in the middle of `read_exact` leaves the frame half-read. After that, the only safe thing to do is close the connection.

## Many clients: a thread per connection

```rust
for stream in listener.incoming() {
    let stream = stream?;
    let shared = Arc::clone(&shared);
    thread::Builder::new()
        .name(format!("conn-{id}"))
        .spawn(move || serve_connection(stream, id, &shared))?;
}
```

This is simple, and fine for hundreds of connections. Each thread costs a stack and a kernel thread, so for tens of thousands use async (exercise 15). Things to add:

- **A connection limit.** Refuse with an error message instead of accepting without bound.
- **Shared state** behind an `Arc<Mutex<..>>`. Hold the lock only while touching the data, never during I/O.
- **Graceful shutdown.** `accept` cannot be interrupted directly. The server sets a "stopping" flag, closes the registered connections (`shutdown(Both)` on a `try_clone` of each), and **connects to itself** to wake `accept`. Then it joins the threads.
- **Cleanup guards.** A `Drop` guard unregisters a connection however its thread ends, panic included.

`listener.set_nonblocking(true)` with a polling loop is the alternative to the self-connect, but it wastes CPU or adds latency. `poll`/`epoll` is what async runtimes are built on.

## The client side

```rust
let mut client = Client::connect("127.0.0.1:7070", Duration::from_secs(5))?;
let id = client.put(b"hello")?;
```

A request-response client writes, flushes, and reads exactly one frame. Turning error frames into `io::Error`s gives callers a single error type.

## Debugging tips

- **`nc` and `xxd`** send hand-made bytes and show the reply. `-N` closes the sending side after stdin ends (a half-close), so the server sees end-of-file.

  ```console
  $ printf 'GET / HTTP/1.1\r\n\r\n' | nc -N 127.0.0.1 7070 | xxd
  00000000: ff00 0000 1675 6e6b 6e6f 776e 2066 7261  .....unknown fra
  00000010: 6d65 2074 6167 2030 7834 37              me tag 0x47
  ```

- **`ss`** lists sockets: `-t` TCP, `-l` listening, `-n` numeric, `-p` with the process. `Recv-Q` on an established socket is data received but not yet read by the application; a growing value means the program stopped reading.

  ```console
  $ ss -tn state established '( sport = :7070 or dport = :7070 )'
  Recv-Q Send-Q Local Address:Port  Peer Address:Port
  0      0          127.0.0.1:7070     127.0.0.1:54796
  0      0          127.0.0.1:54796    127.0.0.1:7070
  $ ss -tan '( sport = :7070 or dport = :7070 )'
  LISTEN    0      128        127.0.0.1:7070       0.0.0.0:*
  TIME-WAIT 0      0          127.0.0.1:54772    127.0.0.1:7070
  ```

  `TIME-WAIT` stays (60 s on Linux) on the side that closed first: here, the clients.
- **The debugger**: each connection is a named thread, blocked in `recv` while it waits:

  ```
  (gdb) info threads
  * 1    Thread ... "pasted" __syscall_cancel_arch () ...
    2    Thread ... "ctrl-c" __syscall_cancel_arch () ...
    3    Thread ... "conn-1" __syscall_cancel_arch () ...
    4    Thread ... "conn-2" __syscall_cancel_arch () ...
  (gdb) thread 3
  (gdb) bt
  #3  __libc_recv (fd=<optimized out>, ...) at ../sysdeps/unix/sysv/linux/recv.c:28
  ...
  #14 paste::proto::read_frame<...> (r=0x7ffff79fd628) at src/proto.rs:85
  ```

- **tcpdump / Wireshark** show the actual segments: `sudo tcpdump -i lo -X port 7070`. They are where you see SYNs, FINs and RSTs.
- `strace -f -e trace=network,read,write` shows every socket system call of every thread.

## Common pitfalls

- Assuming one `read` = one message.
- Forgetting `flush()` on a `BufWriter`.
- No read timeout, so a silent client holds a thread forever.
- Allocating a length taken from the network before checking it.
- Holding a `Mutex` while doing network I/O.
- Closing with unread data, so that a final error message turns into a reset.
- Fixed ports in tests (`127.0.0.1:7070`): parallel tests collide. Bind port 0 and ask `local_addr()`.

## Further reading

- *Rust standard library*: `std::net`, `std::io::{Read, Write, BufRead}`
- *Beej's Guide to Network Programming* (C, but the socket concepts are the same)
- `man 7 tcp`, `man 7 socket`, `man ss`
- The C guide's TCP exercise ([c/17](../../c/17-tcp-sockets/theory.md)), for the same ideas one level down
