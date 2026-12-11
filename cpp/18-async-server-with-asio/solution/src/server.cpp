#include "server.hpp"

#include <asio/as_tuple.hpp>
#include <asio/cancel_after.hpp>
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/ip/v6_only.hpp>
#include <asio/read_until.hpp>
#include <asio/steady_timer.hpp>
#include <asio/strand.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <iostream>
#include <sstream>
#include <string_view>
#include <syncstream>

namespace kvasync {

using asio::ip::tcp;

namespace {

// Errors as values instead of exceptions: co_await yields a tuple (error_code, results...).
constexpr auto use_tuple = asio::as_tuple(asio::use_awaitable);

// Counts a session as active for exactly as long as its coroutine frame lives:
// also when the io_context is destroyed with the coroutine still suspended.
class ActiveGuard {
public:
    explicit ActiveGuard(Stats &s) : stats_(s) { ++stats_.active; }
    ~ActiveGuard() { --stats_.active; }
    ActiveGuard(const ActiveGuard &) = delete;
    ActiveGuard &operator=(const ActiveGuard &) = delete;

private:
    Stats &stats_;
};

} // namespace

std::string to_string(const tcp::endpoint &ep) {
    std::ostringstream out;
    out << ep;  // "127.0.0.1:7878" or "[::1]:7878"
    return out.str();
}

tcp::acceptor make_acceptor(const asio::any_io_executor &ex, const std::string &host, std::uint16_t port) {
    tcp::endpoint ep;
    if (host.empty()) {
        ep = tcp::endpoint(tcp::v6(), port);  // "::": every address
    } else {
        tcp::resolver resolver(ex);
        ep = *resolver.resolve(host, std::to_string(port), tcp::resolver::passive).begin();  // throws asio::system_error
    }
    tcp::acceptor acceptor(ex);
    acceptor.open(ep.protocol());
    acceptor.set_option(tcp::acceptor::reuse_address(true));
    if (host.empty()) {
        acceptor.set_option(asio::ip::v6_only(false));  // accept IPv4 clients too
    }
    acceptor.bind(ep);
    acceptor.listen();
    return acceptor;
}

asio::awaitable<void> session(tcp::socket socket, kv::Store &store, const Options &options, Stats &stats) {
    const ActiveGuard active(stats);
    asio::error_code ignored;
    // Without this, Nagle's algorithm holds back the second of two small replies
    // until the first is acknowledged, and the client delays its acknowledgements:
    // about 40 ms lost per pipelined request on Linux.
    socket.set_option(tcp::no_delay(true), ignored);
    const std::string peer = to_string(socket.remote_endpoint(ignored));
    if (options.log) {
        std::osyncstream(std::clog) << "kvasync: " << peer << " connected\n";
    }
    std::string buffer;
    std::string reason = "disconnected";
    while (true) {
        // Wait for a whole line, but no longer than options.idle: cancel_after
        // starts a timer, and cancels the read if the timer expires first.
        auto [ec, n] = co_await asio::async_read_until(socket, asio::dynamic_buffer(buffer, options.max_line), '\n',
                                                        asio::cancel_after(options.idle, use_tuple));
        if (ec) {
            if (ec == asio::error::operation_aborted) {
                reason = "idle timeout";
            } else if (ec == asio::error::not_found) {  // max_line bytes without '\n'
                reason = "line too long";
                co_await asio::async_write(socket, asio::buffer(std::string_view("ERR line too long\n")), use_tuple);
            } else if (ec != asio::error::eof) {
                reason = ec.message();
            }
            break;
        }
        std::string_view line(buffer.data(), n - 1);  // n includes the '\n'
        if (line.ends_with('\r')) {
            line.remove_suffix(1);
        }
        kv::Reply reply = kv::handle(store, line);
        buffer.erase(0, n);  // bytes after the '\n' stay for the next command
        reply.text += '\n';
        auto [wec, written] = co_await asio::async_write(socket, asio::buffer(reply.text), use_tuple);
        if (wec) {
            reason = wec.message();
            break;
        }
        if (reply.close) {
            break;
        }
    }
    if (options.log) {
        std::osyncstream(std::clog) << "kvasync: " << peer << " " << reason << '\n';
    }
}  // socket's destructor closes the connection

asio::awaitable<void> accept_loop(tcp::acceptor &acceptor, kv::Store &store, const Options &options, Stats &stats) {
    while (true) {
        // Each new socket gets its own strand: its handlers never run concurrently,
        // even with several threads in io_context::run().
        tcp::socket socket(asio::make_strand(acceptor.get_executor()));
        auto [ec] = co_await acceptor.async_accept(socket, use_tuple);
        if (ec == asio::error::operation_aborted) {
            co_return;  // the acceptor was closed: shutting down
        }
        if (ec) {
            // EMFILE (too many open files) and similar: wait a little, keep serving.
            std::osyncstream(std::clog) << "kvasync: accept: " << ec.message() << '\n';
            asio::steady_timer pause(co_await asio::this_coro::executor, std::chrono::milliseconds(100));
            co_await pause.async_wait(use_tuple);
            continue;
        }
        ++stats.accepted;
        const auto ex = socket.get_executor();
        asio::co_spawn(ex, session(std::move(socket), store, options, stats), asio::detached);
    }
}

} // namespace kvasync
