# 14 · Exercise: `pasted`, a paste server over plain TCP

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crate `ctrlc`, for the server's Ctrl-C (Cargo downloads it); everything else is `std`
- `nc` (OpenBSD netcat), `xxd` and `ss` to poke at the server: `sudo apt install netcat-openbsd xxd iproute2`

## Goal

Build a server that stores text "pastes" and serves them back, and its command-line client, using only `std::net`. The protocol is binary, with length-prefixed frames. The server runs a thread per connection, protects itself (size limit, idle timeout, connection limit), and shuts down cleanly.

## The protocol

Every frame is `tag (u8) | length (u32, big-endian) | payload`.

| Tag | Frame | Payload |
|-----|-------|---------|
| `0x01` | `Put` | the paste's bytes |
| `0x02` | `Get` | the id, `u64` big-endian |
| `0x03` | `List` | empty |
| `0x81` | `Created` | the new id, `u64` |
| `0x82` | `Data` | the paste's bytes |
| `0x83` | `Ids` | the ids, 8 bytes each |
| `0xff` | `Error` | a UTF-8 message |

Payloads are limited to 1 MiB.

## Requirements

1. **`proto`**:
   - `write_frame(&mut impl Write, &Frame)` and `read_frame(&mut impl Read) -> io::Result<Option<Frame>>`;
   - `None` on a clean end-of-file between frames, `UnexpectedEof` in the middle of one;
   - `InvalidData` for an unknown tag (checked **before** reading the length), an oversized length (checked **before** allocating) or a malformed payload.
2. **`Server::bind(addr, Config)`, `local_addr()`, `handle()`, `run()`**:
   - a named thread per connection (`conn-N`), with `BufReader`/`BufWriter` and `set_nodelay`;
   - a read timeout: an idle client gets `Error("idle timeout")`, and is disconnected;
   - a protocol error gets `Error(reason)`, and is disconnected; an unknown id is an `Error`, and the connection stays open;
   - more than `max_connections` at once get `Error("server busy, try again later")`;
   - every final error is sent with a lingering close, so that it is not lost to a reset;
   - `run()` returns the number of requests served.
3. **`Handle::shutdown()`** stops accepting (it wakes `accept` by connecting to the server itself), closes every open connection with `shutdown(Both)`, and makes `run()` return once every thread has finished, at once, even with idle clients connected.
4. **`Client::connect(addr, timeout)`**, `put`, `get`, `list`. It tries every resolved address, and turns `Error` frames into `io::Error`s.
5. **Binaries**:
   - `pasted [ADDR]` logs connections to stderr, and stops cleanly on Ctrl-C;
   - `paste [--addr ADDR] put|get ID|list`.
6. **Tests**:
   - every frame round-trips, with the exact bytes of one frame on the wire, decoding **one byte per `read`**, and every kind of bad frame;
   - 8 clients at once, an error that keeps the connection, garbage (`GET / HTTP/1.1`), the idle timeout, the connection limit;
   - pipelining with a half-close, and a shutdown with an idle client connected (in well under a second);
   - the two binaries end to end, stopping the server with `SIGINT`.

   Every test binds port 0. Run them many times (`cargo nextest run --stress-count 30`) to catch races.

## Example

```console
$ pasted &
pasted: listening on 127.0.0.1:7070
$ echo "hello over tcp" | paste put
pasted: [1] 127.0.0.1:54760: connected
pasted: [1] 127.0.0.1:54760: closed after 1 request(s)
1
$ paste get 1
hello over tcp
$ printf '\x02\x00\x00\x00\x08\x00\x00\x00\x00\x00\x00\x00\x01' | nc -N 127.0.0.1 7070 | xxd
00000000: 8200 0000 0f68 656c 6c6f 206f 7665 7220  .....hello over
00000010: 7463 700a                                tcp.
$ printf 'GET / HTTP/1.1\r\n\r\n' | nc -N 127.0.0.1 7070 | xxd
00000000: ff00 0000 1675 6e6b 6e6f 776e 2066 7261  .....unknown fra
00000010: 6d65 2074 6167 2030 7834 37              me tag 0x47
$ kill -INT %1
pasted: stopped after 3 request(s)
```

## Questions

1. Send a `Get` frame in two pieces, with `sleep 1` between them (`(printf ...; sleep 1; printf ...) | nc -N ...`). Why does it still work? What would break if `read_frame` used `read` instead of `read_exact`?
2. Remove the lingering close from the "busy" path, so that the server just writes and drops the socket. Run the busy test 30 times. What error does the client get, and why is the server's message lost although it was sent first?
3. Why does `read_frame` check the tag before the length? What would `GET / HTTP/1.1` produce otherwise?
4. Comment out `writer.flush()` in the server. What does `paste list` do, after how long does it give up, and with which error? (Look at `Client::connect`.) Which side times out first if the client has no timeout?
5. Start the server, connect with `nc 127.0.0.1 7070` and type nothing. What do `ss -tn` and the server's log show, and after how long?
6. Why does `Handle::shutdown` connect to the server itself? What else could wake a thread blocked in `accept`?

## Stretch goals

- A `Delete` frame, and paste expiry: every paste is deleted after a TTL by a background thread.
- Persist the store to a file on shutdown, and load it on start.
- A line-based admin port (`STATS`, `QUIT`) next to the binary one, usable with `nc`. How does it handle a 10 MB line?
- Replace the thread per connection with a fixed pool of threads (exercise 11's `ThreadPool`). What happens to the idle timeout's role?
