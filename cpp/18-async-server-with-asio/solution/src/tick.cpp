// tick: how an io_context runs callbacks, timers and coroutines on one thread.
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/io_context.hpp>
#include <asio/post.hpp>
#include <asio/steady_timer.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <chrono>
#include <print>
#include <string>

using namespace std::chrono_literals;

namespace {

const auto start = std::chrono::steady_clock::now();

void say(const std::string &what) {
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    std::println("{:>4} ms | {}", ms.count(), what);
}

// A coroutine: reads like sequential code, but each co_await gives the thread
// back to the io_context until the timer expires.
asio::awaitable<void> countdown(std::string name, int from, std::chrono::milliseconds step) {
    asio::steady_timer timer(co_await asio::this_coro::executor);
    for (int i = from; i > 0; --i) {
        timer.expires_after(step);
        co_await timer.async_wait(asio::use_awaitable);
        say("coroutine " + name + ": " + std::to_string(i));
    }
    say("coroutine " + name + ": done");
}

} // namespace

int main() {
    asio::io_context ctx;

    // A callback: called by run() when the timer expires.
    asio::steady_timer once(ctx, 200ms);
    once.async_wait([](const asio::error_code &ec) { say("callback: 200 ms timer, " + ec.message()); });

    // A timer cancelled before it expires: its callback still runs, with operation_aborted.
    asio::steady_timer cancelled(ctx, 1s);
    cancelled.async_wait([](const asio::error_code &ec) { say("callback: 1 s timer, " + ec.message()); });

    asio::post(ctx, [&] {
        say("posted function: runs first, then cancels the 1 s timer");
        cancelled.cancel();
    });

    asio::co_spawn(ctx, countdown("A", 3, 80ms), asio::detached);
    asio::co_spawn(ctx, countdown("B", 2, 140ms), asio::detached);

    say("main: nothing has run yet");
    ctx.run();  // runs everything above, on this thread, until no work is left
    say("main: run() returned: no work left");
}
