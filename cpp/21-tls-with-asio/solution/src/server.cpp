#include "tls/tls.hpp"

#include <asio/as_tuple.hpp>
#include <asio/cancel_after.hpp>
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/ip/v6_only.hpp>
#include <asio/read_until.hpp>
#include <asio/ssl/error.hpp>
#include <asio/steady_timer.hpp>
#include <asio/strand.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <iostream>
#include <sstream>
#include <syncstream>

namespace tls {

using asio::ip::tcp;

namespace {

constexpr auto use_tuple = asio::as_tuple(asio::use_awaitable);

std::string to_string(const tcp::endpoint &ep) {
    std::ostringstream out;
    out << ep;
    return out.str();
}

} // namespace

tcp::acceptor make_acceptor(const asio::any_io_executor &ex, const std::string &host, std::uint16_t port) {
    tcp::endpoint ep;
    if (host.empty()) {
        ep = tcp::endpoint(tcp::v6(), port);
    } else {
        tcp::resolver resolver(ex);
        ep = *resolver.resolve(host, std::to_string(port), tcp::resolver::passive).begin();
    }
    tcp::acceptor acceptor(ex);
    acceptor.open(ep.protocol());
    acceptor.set_option(tcp::acceptor::reuse_address(true));
    if (host.empty()) {
        acceptor.set_option(asio::ip::v6_only(false));
    }
    acceptor.bind(ep);
    acceptor.listen();
    return acceptor;
}

asio::awaitable<void> session(tcp::socket socket, asio::ssl::context &ctx, const Options &options, Stats &stats) {
    asio::error_code ignored;
    socket.set_option(tcp::no_delay(true), ignored);
    const std::string peer = to_string(socket.remote_endpoint(ignored));
    const auto log = [&](const std::string &what) {
        if (options.log) {
            std::osyncstream(std::clog) << "tlsecho: " << peer << ": " << what << '\n';
        }
    };

    // The TLS stream wraps the TCP socket: reads and writes go through OpenSSL.
    asio::ssl::stream<tcp::socket> stream(std::move(socket), ctx);
    auto [hec] = co_await stream.async_handshake(asio::ssl::stream_base::server,
                                                 asio::cancel_after(options.handshake_timeout, use_tuple));
    if (hec) {
        ++stats.failed_handshakes;
        log("handshake failed: " + hec.message());
        co_return;
    }
    ++stats.handshakes;
    const std::string client = peer_subject(stream.native_handle());
    log(describe(stream.native_handle()) + (client.empty() ? "" : ", client " + client));

    std::string buffer;
    std::string reason = "closed";
    while (true) {
        auto [ec, n] = co_await asio::async_read_until(stream, asio::dynamic_buffer(buffer, 64 * 1024), '\n',
                                                        asio::cancel_after(options.idle, use_tuple));
        if (ec) {
            if (ec == asio::ssl::error::stream_truncated) {
                // The TCP connection ended without TLS's close_notify: an attacker
                // could have cut the data short. Fine for a line protocol whose
                // lines are complete; fatal for a protocol framed by "until close".
                reason = "closed without close_notify";
            } else if (ec == asio::error::operation_aborted) {
                reason = "idle timeout";
            } else if (ec != asio::error::eof) {
                reason = ec.message();
            }
            break;
        }
        ++stats.lines;
        const std::string reply = buffer.substr(0, n);
        buffer.erase(0, n);
        auto [wec, written] = co_await asio::async_write(stream, asio::buffer(reply), use_tuple);
        if (wec) {
            reason = wec.message();
            break;
        }
    }
    if (reason == "closed") {
        // Our close_notify, so the client knows it got everything. Bounded: a peer
        // that never answers must not keep this coroutine alive.
        co_await stream.async_shutdown(asio::cancel_after(std::chrono::seconds(2), use_tuple));
    }
    log(reason);
}

asio::awaitable<void> accept_loop(tcp::acceptor &acceptor, asio::ssl::context &ctx, const Options &options,
                                  Stats &stats) {
    while (true) {
        tcp::socket socket(asio::make_strand(acceptor.get_executor()));
        auto [ec] = co_await acceptor.async_accept(socket, use_tuple);
        if (ec == asio::error::operation_aborted) {
            co_return;
        }
        if (ec) {
            std::osyncstream(std::clog) << "tlsecho: accept: " << ec.message() << '\n';
            asio::steady_timer pause(co_await asio::this_coro::executor, std::chrono::milliseconds(100));
            co_await pause.async_wait(use_tuple);
            continue;
        }
        const auto ex = socket.get_executor();
        asio::co_spawn(ex, session(std::move(socket), ctx, options, stats), asio::detached);
    }
}

} // namespace tls
