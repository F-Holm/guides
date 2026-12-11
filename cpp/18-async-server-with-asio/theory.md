# 18 · An asynchronous server with Asio

## Goals

- Understand the `io_context` event loop: asynchronous operations, completion handlers, `run()`.
- Write asynchronous code as coroutines: `asio::awaitable`, `co_await`, `co_spawn`.
- Handle errors, timeouts and cancellation, and run one `io_context` on several threads safely with strands.
- Shut a server down cleanly, and know the lifetime rules that coroutines add.

## Why asynchronous?

Exercise 17's server uses one thread per client. Each thread mostly waits in `recv`, and each costs a stack (8 MiB of address space by default on Linux), kernel scheduling, and context switches. That is fine for a hundred clients, and expensive for ten thousand.

An **asynchronous** server starts an operation ("read from this socket"), then does other work. When the operation completes, it runs a **completion handler**. One thread can wait for thousands of sockets at once, using `epoll` on Linux and `kqueue` on BSD/macOS. Asio wraps those, plus timers, signals, name resolution and TLS (exercise 21), behind one portable model.

## Asio: standalone or Boost

Asio comes in two forms with the same API: **standalone Asio** (`#include <asio.hpp>`, namespace `asio`) and **Boost.Asio** (`#include <boost/asio.hpp>`, namespace `boost::asio`). Both are header-only. This exercise uses standalone Asio 1.39:

```sh
scripts/fetch-asio.sh               # the Makefile runs it: download, check SHA-256, unpack into third_party/
sudo apt install libasio-dev        # or the distribution's package: Ubuntu 26.04 has 1.30.2
```

The solution needs Asio ≥ 1.31 for `asio::cancel_after`. That is why it pins its own version instead of using the distribution's package, the same choice exercise 14 made for GoogleTest. With CMake, `FetchContent` downloads the same archive. Asio has no CMake package, so the solution defines an `INTERFACE` target that carries the include directory (as `SYSTEM`), the `ASIO_NO_DEPRECATED` definition and the threads library.

## The `io_context`

```cpp
asio::io_context ctx;
asio::steady_timer timer(ctx, 200ms);
timer.async_wait([](const asio::error_code &ec) {       // starts the wait, returns at once
    std::println("200 ms later: {}", ec.message());
});
asio::post(ctx, [] { std::println("posted"); });         // "run this soon"
ctx.run();       // runs handlers until no work is left, then returns
```

- `async_*` functions **start** an operation and return immediately. The handler runs later, **inside `run()`**, on the thread that called `run()`.
- `run()` returns when there is no pending work. To keep a server's `run()` alive with nothing pending, keep an operation pending (an `async_accept`), or hold an `asio::executor_work_guard`.
- A cancelled operation (`timer.cancel()`, `socket.close()`) still calls its handler, with `asio::error::operation_aborted`. Every handler must check its error code.

The `tick` program shows the order of events (times from one run):

```
   0 ms | main: nothing has run yet
   0 ms | posted function: runs first, then cancels the 1 s timer
   0 ms | callback: 1 s timer, Operation aborted.
  80 ms | coroutine A: 3
 140 ms | coroutine B: 2
 160 ms | coroutine A: 2
 200 ms | callback: 200 ms timer, Success
 240 ms | coroutine A: 1
 240 ms | coroutine A: done
 280 ms | coroutine B: 1
 280 ms | coroutine B: done
 280 ms | main: run() returned: no work left
```

Everything ran on **one** thread, interleaved, and nothing ran before `run()`.

## From callbacks to coroutines

With callbacks, each step of a conversation is a separate function, and state must be kept alive by hand (typically `std::enable_shared_from_this`):

```cpp
void Session::read() {
    asio::async_read_until(socket_, asio::dynamic_buffer(buffer_), '\n',
        [self = shared_from_this()](asio::error_code ec, std::size_t n) {
            if (!ec) self->reply(n);                // ...which starts a write, whose handler calls read()...
        });
}
```

C++20 coroutines let the same logic read top to bottom:

```cpp
asio::awaitable<void> session(tcp::socket socket) {
    std::string buffer;
    while (true) {
        std::size_t n = co_await asio::async_read_until(socket, asio::dynamic_buffer(buffer), '\n',
                                                        asio::use_awaitable);
        std::string reply = handle(buffer.substr(0, n - 1)) + "\n";
        buffer.erase(0, n);
        co_await asio::async_write(socket, asio::buffer(reply), asio::use_awaitable);
    }
}
```

- `asio::awaitable<T>` is the return type of an Asio coroutine; `co_return value;` gives its result.
- `co_await op(..., asio::use_awaitable)` **suspends** the coroutine: the thread goes back to `run()` and serves others. When the operation completes, the coroutine **resumes** where it stopped.
- Local variables (`buffer`, `socket`) live in the **coroutine frame**, on the heap, and survive across suspensions: no `shared_from_this`.
- `asio::co_spawn(executor, session(std::move(socket)), asio::detached)` starts a coroutine. The last argument is the completion token: `detached` ignores the result, and a function `void(std::exception_ptr)` receives an exception that escaped.

### Errors: exceptions or values

With `asio::use_awaitable`, a failed operation throws `asio::system_error`. With `asio::as_tuple(asio::use_awaitable)`, it returns the error code with the results. That suits a server, where `eof` and timeouts are normal events, not exceptional ones:

```cpp
constexpr auto use_tuple = asio::as_tuple(asio::use_awaitable);
auto [ec, n] = co_await asio::async_read_until(socket, asio::dynamic_buffer(buffer), '\n', use_tuple);
if (ec == asio::error::eof) { /* the client closed */ }
```

The solution uses both: values in the server (`session`), exceptions in the load generator (`kvbench`), where any failure ends the client.

### Timeouts: `cancel_after`

Asio sockets have no timeout option. A timeout is a timer that cancels the operation. `asio::cancel_after` (Asio 1.31+) wraps a completion token to do exactly that:

```cpp
auto [ec, n] = co_await asio::async_read_until(socket, asio::dynamic_buffer(buffer), '\n',
                                               asio::cancel_after(5min, use_tuple));
if (ec == asio::error::operation_aborted) { /* idle for 5 minutes */ }
```

The limit is **per operation**: it restarts with each command. With older Asio versions, use a `steady_timer` and `asio::experimental::awaitable_operators` (`co_await (read(...) || timer.async_wait(...))`).

### Lifetimes: the coroutine pitfall

A coroutine's parameters are copied into its frame, but a **reference** parameter copies only the reference. The coroutine may run long after the caller returned:

```cpp
asio::awaitable<void> session(tcp::socket socket, kv::Store &store);   // store must outlive the session
asio::co_spawn(ex, session(std::move(socket), store), asio::detached);
```

- **By value**: the socket, strings, small options. They then belong to the coroutine.
- **By reference**: only what certainly outlives every coroutine. `kvasync` declares the store and the statistics **before** the `io_context`, so they are destroyed **after** it.
- Never pass a temporary to a reference parameter, such as `session(std::move(s), std::string("x"))` to a `const std::string &`. The temporary dies at the end of the `co_spawn` statement, long before the first `co_await` returns. The same applies to lambdas that are coroutines: their captures live in the lambda object, not in the frame.

## Several threads: strands

Call `ctx.run()` from N threads, and handlers run on any of them, concurrently. Two handlers of the **same** socket (a read and its timeout timer, for example) must not run at the same time. A **strand** is an executor that runs its handlers one at a time, in order, on whichever thread is free:

```cpp
asio::io_context ctx(threads);                              // a hint: how many threads will run it
tcp::socket socket(asio::make_strand(ctx));                 // the socket's operations use this strand
co_await acceptor.async_accept(socket, use_tuple);
asio::co_spawn(socket.get_executor(), session(std::move(socket), ...), asio::detached);  // the coroutine too
```

Each session gets its own strand: sessions still run in parallel with each other, but never with themselves. The acceptor and the signal handler share another strand, because the signal handler closes the acceptor. Shared data that crosses strands, such as the store, still needs its mutex.

More threads are not automatically faster. Here, with the work per request tiny, `kvbench -c 50 -n 200` measured about 97 000 requests/s with `-j 1`, and 51 000 with `-j 4`: the threads mostly compete for the same queue. Threads help when handlers do real CPU work.

## Clean shutdown

`asio::signal_set` turns `SIGINT`/`SIGTERM` into an asynchronous operation, so no signal-safety rules apply in its handler:

```cpp
asio::signal_set signals(control, SIGINT, SIGTERM);
signals.async_wait([&](const asio::error_code &ec, int sig) {
    if (ec) return;
    acceptor.close();   // the accept loop's pending async_accept completes with operation_aborted
    ctx.stop();         // run() returns in every thread, even with clients connected
});
```

After `run()` returns, **destroying the `io_context` destroys every pending handler**, including the frames of suspended coroutines. Each frame's local variables are destroyed, so each socket closes and each RAII guard runs (`ActiveGuard` decrements the count of open sessions). The code after the `co_await` never runs: a session stopped this way logs no "disconnected" line.

## A load generator

`kvbench` opens many connections from **one** thread, each a coroutine that pipelines `SET`/`GET` pairs and checks every reply:

```console
$ kvbench -c 50 -n 200
50 connections x 200 rounds: 20000 requests in 0.21 s (97136 requests/s)
```

The first version of this server took 8.8 seconds for the same run. Its replies to two pipelined commands were two small writes, and Nagle's algorithm, combined with the client's delayed acknowledgements, held back each second reply for about 40 ms. `socket.set_option(tcp::no_delay(true))` fixed it, and exercise 17's server had the same problem (see its theory).

## Debugging tips

- **Asynchronous stacks are short on meaning.** A breakpoint inside a coroutine shows the coroutine, then Asio's machinery down to `run()`, not the logical caller. Here, `accept_loop` spawned the session, but does not appear; 40 frames of Asio do:

  ```
  #0  kv::handle (store=..., line="GET a") at src/kv.cpp:56
  #1  kvasync::session (frame_ptr=0x55555560e650) at src/server.cpp:101
  #2  std::__n4861::coroutine_handle<void>::resume (...)
  #3  asio::detail::awaitable_frame_base<asio::any_io_executor>::resume (...)
      ... timed_cancel_op, strand_executor_service, scheduler ...
  #42 asio::io_context::run (this=0x7fffffffd320) at third_party/asio/include/asio/impl/io_context.ipp:61
  #43 main (argc=5, argv=0x7fffffffd658) at src/kvasync.cpp:85
  ```

  Use `bt 3` (gdb) or `bt 3` (lldb) to see just your frames. When stepping, `skip -rfu ^asio::` (gdb) or `settings set target.process.thread.step-avoid-regexp ^(std|asio)::` (lldb) keeps you out of library code. Logging the peer and an event per step (as the session does) is often faster than stepping.
- **"Nothing happens"**: is a thread in `run()`? Did `run()` return early because no work was pending? Is the handler waiting on a strand behind a blocking call? Never block (sleep, a blocking `read`, a long computation) inside a handler or a coroutine: it stops every other client on that thread.
- **Crashes after shutdown or in odd places**: usually a lifetime error. A reference parameter, or a captured `this`, outlived its object. Run the tests under ASan (`make MODE=asan test`).
- **Races with several threads**: TSan (`make MODE=tsan test`) understands strands and Asio's internal synchronization.
- **Leaks at exit**: a coroutine that never completes keeps its frame and its socket. Destroying the `io_context` destroys them; LSan reports any that you lose otherwise.

## Common pitfalls

- Forgetting to check `ec` in a handler, or treating `operation_aborted` as an error during shutdown.
- Blocking inside a handler or a coroutine.
- Reference parameters (or temporaries) whose lifetime ends before the coroutine.
- Using a socket from two strands, or from a strand and a plain thread.
- Expecting more threads to make a server faster.
- Destroying an object with pending operations without cancelling them, while the `io_context` keeps running.
- Mixing standalone Asio and Boost.Asio types: `asio::io_context` and `boost::asio::io_context` are unrelated.

## Further reading

- Asio documentation: *Overview*, *C++20 Coroutines Support*, *Strands*, *Per-Operation Cancellation*, <https://think-async.com/Asio/>
- Asio's examples: `src/examples/cpp20/coroutines/` in the Asio source
- Lewis Baker, *C++ Coroutines: Understanding operator co_await*
