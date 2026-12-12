# 22 · Capstone exercise: a TLS chat server

## Dependencies

- Rust ≥ 1.88 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- A C compiler, to build `aws-lc-rs`: `sudo apt install build-essential`
- The crates `tokio`, `tokio-util`, `tokio-stream`, `futures-util`, `tokio-rustls`, `x509-parser`, `clap`, `anyhow`, `tracing` and `tracing-subscriber`; for the tests, `rcgen` and `time` (Cargo downloads them)
- `openssl` (used by the tests) and `ss`: `sudo apt install openssl iproute2`
- Optional: `cargo-nextest`, to repeat the tests

## Goal

Write `chatd`, a multi-room chat server over TLS 1.3, and `chat`, its client. Users are identified by their certificates. The rules of the chat are separate from the I/O, and no client can harm the server or the other users, by reading slowly, staying silent, or sending too much.

## The protocol

UTF-8 lines over mutual TLS. The user name is the common name of the client's certificate: 1 to 32 of `[a-z0-9_-]`, starting with a letter.

| A user sends | Effect |
|--------------|--------|
| `text` | `<name> text`, to everyone in the room, the sender included |
| `/join #room` | moves to another room (`#` and 1 to 32 of `[a-z0-9-]`) |
| `/who` | `* in #room: alice bob` |
| `/rooms` | `* rooms: #dev(1) #lobby(2)`, only those with members |
| `/msg user text` | `[private] <alice> text` to the user, `[private to bob] text` to the sender |
| `/quit` | `* bye`, and a clean close |

- After login: `* welcome, alice; you are in #lobby`.
- Arrivals and departures: `* bob joined #dev`, `* bob left #lobby`, to the rest of the room.
- Errors start with `! `. A message has at most 1000 characters.
- A name that is already connected is refused: `! alice is already connected`.

It is the protocol of [C++ exercise 22](../../cpp/22-capstone-tls-chat/exercise.md).

## Requirements

1. **`Hub`**: all the rules, with no I/O, no async and no locks. Output is a queue of `(connection, line)`. Control characters in messages are replaced by `U+FFFD`.
2. **The server**:
   - one task owns the hub, and the sessions talk to it through channels;
   - each client has a queue with a limit in bytes (256 KiB). Past it, the client is disconnected, and the others are told that it left;
   - limits for the handshake (10 s), writing (10 s), an idle user (1 h), the length of a line (16 KiB), and the number of connections;
   - sessions end with `close_notify`, and lose none of their last lines.
3. **`chatd -c CERT -k KEY -a CLIENT_CA [-H HOST] [-p PORT] [-j THREADS]`**:
   - prints `listening on ADDRESS` on standard output, and logs to standard error;
   - on `SIGINT` or `SIGTERM`, it sends `* server shutting down` to everyone, waits for the sessions (5 s at most), and logs the totals.
4. **`chat -C CA -c CERT -K KEY HOST [PORT]`**:
   - sends its standard input, and prints what arrives, at the same time;
   - at the end of the input it sends `/quit`, and prints what is left;
   - exits with 1 if the connection fails or the certificate is refused;
   - when the server closes, it ends at once, without waiting for a key.
5. **Tests** at four levels: the hub, the queue, the server in the same process, and the programs. Include:
   - an untrusted certificate, an invalid name, a duplicate;
   - a client that does not read, one that says nothing, and one that vanishes;
   - eight users talking at once, who all see the same conversation;
   - `openssl s_client` as a client, and `SIGTERM`.
6. **`examples/certs.rs DIR USER...`** creates the certificates, and **`examples/load.rs CLIENTS MESSAGES [THREADS]`** measures deliveries per second and latency.

## Example

```console
$ cargo run -q --example certs -- certs alice bob
certificates for alice, bob in certs
$ chatd -c certs/server.pem -k certs/server.key -a certs/ca.pem
listening on [::]:6697
INFO session{id=1 peer=[::ffff:127.0.0.1]:43572}: tls_chat::server: bob logged in
INFO session{id=2 peer=[::ffff:127.0.0.1]:43584}: tls_chat::server: alice logged in
...
INFO chatd: stopped: 2 connection(s), 2 login(s), 0 too slow, 4 line(s)
```

```console
$ chat -C certs/ca.pem -c certs/alice.pem -K certs/alice.key localhost
* welcome, alice; you are in #lobby
hi bob
<alice> hi bob
/msg bob see you in #dev
[private to bob] see you in #dev
/join #dev
* alice joined #dev
/rooms
* rooms: #dev(1) #lobby(1)
```

```console
$ cargo run --release --example load -- 1000 2000 4
1000 clients connected in 2.61 s
2000 lines to 1000 clients: 1602853 deliveries/s, latency p50 3.05ms, p99 10.33ms
```

## How to start

1. The hub and its tests. They are half of the program, and need nothing else.
2. A server without TLS and with one room, tested with `nc`.
3. The outbox, and the slow client's test.
4. TLS, and names from certificates.
5. The client, the shutdown, and the tests of the programs.

## Questions

1. Stop a client with `kill -STOP`, and send lines from another. How many are sent before the server disconnects it? Where were they all? (`ss -tn`)
2. Replace the outbox with a bounded channel and `send(line).await`. Which test fails, and what would happen in production?
3. In `conversation`, what would go wrong if the writer were a separate task from `tokio::spawn`, and the reader ended first?
4. Why does the server read for a second after closing its side? Remove it, and send a lot of input just before a refusal.
5. Run the load example with 1 and with 4 threads. Which part of the work became parallel? Find the limit of the hub's task: how many rooms would you need before a second hub task helped?
6. Compare this program with the C++ one: what does the compiler check here that was a comment, or a sanitizer's job, there? What was easier there?

## Stretch goals

- History: the last 50 lines of each room, shown on `/join`. They belong in the hub. How do you test them?
- Persistence: save the history with serde (exercise 17), without blocking the hub.
- A terminal interface for `chat` with `ratatui`: the messages above, the line that you are writing below.
- Revocation lists, and new certificates without a restart (exercise 19).
- Metrics for Prometheus with axum (exercise 16): users, rooms, lines per second, the size of the largest outbox.
- A container image with a multi-stage build (the docker guide), and a fuzz test of `Hub::handle`.
