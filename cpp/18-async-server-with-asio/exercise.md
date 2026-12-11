# 18 · Exercise: the key-value server, asynchronous

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18 (C++20 coroutines), `make` or `cmake` ≥ 3.25
- `curl` (the Makefile downloads Asio 1.39 into `third_party/`; CMake uses `FetchContent`)
- Exercise 17's `kvclient` and `kvserver` are handy for comparisons, but not required

```sh
sudo apt install build-essential clang cmake ninja-build curl gdb lldb   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build curl gdb lldb           # Fedora
xcode-select --install && brew install cmake ninja                       # macOS
```

Distribution packages (`libasio-dev`, `asio-devel`, `brew install asio`) may be older than 1.31, which lacks `asio::cancel_after`. The solution pins its own copy.

## Goal

Rewrite exercise 17's server with Asio: one `io_context`, one coroutine per connection, no thread per client. Then write a load generator to measure it, and a small program that shows how the event loop orders work.

## Requirements

1. **`tick`**: a demo, on one thread, of:
   - a callback timer;
   - a posted function that cancels a second timer (whose handler then reports `Operation aborted.`);
   - two coroutines counting down with different periods;
   - `run()` returning when no work is left.

   Each line shows the elapsed milliseconds (see the theory for the expected order).
2. **`kvasync [-H host] [-p port] [-t idle-seconds] [-j threads] [-q]`**:
   - The same protocol and replies as exercise 17 (reuse `kv::Store` and `kv::handle`); prints `listening on ADDRESS`.
   - Accepts with a coroutine (`accept_loop`), and serves each client with its own coroutine (`session`), spawned with `co_spawn`.
   - Uses `cancel_after` to disconnect a client that sends nothing for `-t` seconds, and logs `idle timeout`.
   - When a line exceeds 64 KiB, replies `ERR line too long` and closes the connection.
   - With `-j N`, runs the `io_context` on N threads. Each session runs on its own strand, and the acceptor and the signal handler share a strand.
   - `-q` turns off the per-connection log lines.
   - Errors are values in the server (`as_tuple`): `eof`, timeouts and resets end one session, never the server.
3. **Shutdown**: on `SIGINT`/`SIGTERM` (an `asio::signal_set`), `kvasync`:
   - closes the acceptor and stops the `io_context`;
   - joins its threads, prints `kvasync: stopped after N connection(s); closing M still open`;
   - destroys the `io_context`, which closes the remaining connections;
   - exits 0, within a second.
4. Count active sessions with an RAII guard in the coroutine. Show that the count returns to 0 when the `io_context` is destroyed with sessions still suspended.
5. **`kvbench [-H host] [-p port] [-c connections] [-n rounds]`**:
   - runs `connections` client coroutines on one thread; each does `rounds` round trips of a pipelined `SET key i` + `GET key`, and checks both replies;
   - prints `C connections x N rounds: R requests in S s (X requests/s)`;
   - exits 1 on any wrong reply or failed connection, with the first error.
   - It must also work against exercise 17's `kvserver`.
6. Tests:
   - a C++ test that runs the server in-process on a free port, with blocking Asio clients. It covers the protocol over the network, pipelining, 200 concurrent clients (with 1 and 4 threads), the idle timeout, an over-long line, and stopping with clients connected;
   - an end-to-end script.

   Run them under ASan and TSan.

## Measure

Run `kvbench -c 50 -n 200` against:
- `kvasync -j 1`;
- `kvasync -j 4`;
- exercise 17's `kvserver`.

Then remove `tcp::no_delay` from the session and measure again. Explain each difference (see the theory). The solution measured these on a 12-thread laptop:

| Server | Time for 20 000 requests |
|--------|--------------------------|
| `kvasync -j 1` | 0.21 s |
| `kvasync -j 4` | 0.39 s |
| exercise 17's `kvserver` | 0.30 s |
| `kvasync` or `kvserver` without `TCP_NODELAY` | 8.8 s |

## How to test

```sh
cd solution
make test                    # downloads Asio on the first build; test_async + tests/cli.sh
make MODE=asan test
make MODE=tsan test          # -j 4 sessions on strands: no data races
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

`tests/cli.sh` talks to the server with bash's `/dev/tcp`, so `nc` is not needed:

```sh
exec 3<>/dev/tcp/127.0.0.1/7878            # open a TCP connection as descriptor 3
printf 'SET a 1\nQUIT\n' >&3
cat <&3                                     # OK, BYE; ends when the server closes
```

## Stretch goals

- Write the session again with callbacks and `std::enable_shared_from_this`, and compare the two versions.
- Replace `cancel_after` with a `steady_timer` and `asio::experimental::awaitable_operators` (`co_await (read || timer)`), as you would with Asio < 1.31.
- Limit the number of concurrent sessions: past N, reply `ERR busy` and close.
- Graceful drain: on the first signal, stop accepting and let current clients finish (up to 5 s); on a second signal, stop at once. Hint: keep the sessions' sockets in a registry, and close them on their strands with `asio::post`.
- Add `WATCH key`: the client receives `CHANGED key value` whenever another client sets it. This needs a per-session outgoing queue, a preview of the capstone's chat.
