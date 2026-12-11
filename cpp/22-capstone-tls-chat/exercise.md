# 22 · Capstone exercise: a TLS chat server

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake` ≥ 3.25
- OpenSSL 3: the development files and the command line tool
- `curl` (downloads Asio on the first build), `ss` (iproute2), for the debugging part

```sh
sudo apt install build-essential clang cmake ninja-build libssl-dev openssl curl iproute2   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build openssl-devel openssl curl iproute         # Fedora
xcode-select --install && brew install cmake ninja openssl@3                                # macOS (no ss: use netstat)
```

## Goal

Write `chatd`, a multi-room chat server over TLS 1.3, and `chat`, its client. Users log in with client certificates: the certificate's common name is the user name. Separate the chat's rules from the I/O, run on several threads, and make sure that a client that stops reading cannot hurt the server or the other users.

## Requirements

1. **`scripts/make-certs.sh [DIR [USER...]]`** creates a CA, a `localhost` server certificate, one client certificate per user (`CN=USER`, `clientAuth`; default users alice, bob and carol), and `mallory`, signed by another CA. Running it again with new names adds users with the same CA.
2. **The `Hub`** (no I/O, safe to call from any thread):
   - members join `#lobby` on login. A name already connected is refused;
   - a plain line goes to everyone in the sender's room as `<name> text`. Lines over 1000 characters are refused;
   - commands:
     - `/join #room` (rooms are `#` plus 1 to 32 of `[a-z0-9-]`);
     - `/who` (the members of your room);
     - `/rooms` (each room and its number of members; empty rooms disappear);
     - `/msg user text` (private; the sender gets a copy);
     - `/quit`.
   - joins and departures are announced as `* name joined #room` and `* name left #room`. Errors start with `! `.
   - members are reached only through an interface with `name()` and `deliver(line)`. `deliver` must not block or call back into the `Hub`.
3. **`chatd -c CERT -k KEY -a CLIENT_CA [-H host] [-p port] [-j threads] [-q]`** (port 6697 by default):
   - **Sessions**: one session per connection, on its own strand, with a reader and a writer coroutine and a queue of outgoing lines. Handshake, idle and write timeouts;
   - **Identity**: the user name is the verified certificate's common name;
   - **Slow clients**: a client whose queue exceeds a limit (256 KiB) is disconnected;
   - **Endings**: `/quit` ends with `* bye` and `close_notify`;
   - **Signals**: on `SIGINT`/`SIGTERM`, it announces `* server shutting down`, stops, and prints totals.
4. **`chat -C CA -c CERT -K KEY HOST PORT`**: verifies the server (chain and host name), then sends stdin lines and prints incoming lines at the same time. At the end of stdin it sends `/quit`. Exit status 1 when the server refuses the client's certificate.
5. **Tests**:
   - unit tests for every `Hub` rule, with fake members;
   - an in-process server with four threads: a conversation, a refused duplicate name, a refused untrusted certificate, a slow reader disconnected;
   - an end-to-end script: clients with stdin from a pipe, a file and a FIFO; `openssl s_client` with and without a client certificate; `mallory` refused; the shutdown notice;
   - all of it under ASan and TSan.

## Example

```console
$ scripts/make-certs.sh certs
make-certs.sh: certificates for alice bob carol in certs
$ chatd -c certs/server.pem -k certs/server.key -a certs/ca.pem
listening on [::]:6697
chatd: [::ffff:127.0.0.1]:43622 (bob): logged in
chatd: [::ffff:127.0.0.1]:43624 (alice): logged in
...
```

alice:

```console
$ chat -C certs/ca.pem -c certs/alice.pem -K certs/alice.key localhost 6697
* welcome, alice; you are in #lobby
hi bob
<alice> hi bob
/join #dev
* alice joined #dev
/msg bob see you in #dev
[private to bob] see you in #dev
/rooms
* rooms: #dev(1) #lobby(1)
```

bob, who was already connected:

```
* welcome, bob; you are in #lobby
* alice joined #lobby
<alice> hi bob
* alice left #lobby
[private] <alice> see you in #dev
```

## How to test

```sh
cd solution
make test                    # makes build/certs once, then test_chat + tests/cli.sh
make MODE=asan test
make MODE=tsan test
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

Then try the slow reader by hand: connect a client, stop it with `kill -STOP`, send a few megabytes from another client, and watch `ss -tn` until the server disconnects it.

## Questions

1. Why may `deliver` not write to the socket directly? Why may it not call `hub.handle`?
2. What happens if the writer coroutine captures `this` instead of a `shared_ptr` to its session? Make the change, and find a test that makes ASan report it.
3. The slow-reader test needed about 2 000 lines to trigger a disconnect, with a 64 KiB limit. Where were the other 1.7 MB?
4. With one mutex for the whole `Hub`, what limits the number of messages per second? How would you measure it?

## Stretch goals

- **Persistence and history**: the last 50 messages of each room, shown on `/join`.
- **Revocation**: load a CRL (`X509_STORE_add_crl`, `X509_V_FLAG_CRL_CHECK`) and refuse a revoked user. Revoke bob with `openssl ca -revoke`.
- **Graceful shutdown**: send `close_notify` to every session and wait (with a deadline) until all of them have closed.
- **A load test**: 1 000 clients in one room, and the messages per second and the latency with `-j 1` and `-j 8`. Where is the time spent? (`perf record -g`, then `perf report`.)
- **A Dockerfile** for `chatd` (the docker guide): a multi-stage build and a non-root user, with the certificates mounted as a volume.
- **Compare it with C exercise 27**: the lines of code, the bugs you met in each, and what each design makes easy.
