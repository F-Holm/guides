#include "http/server.hpp"

#include <asio/as_tuple.hpp>
#include <asio/cancel_after.hpp>
#include <asio/co_spawn.hpp>
#include <asio/completion_condition.hpp>
#include <asio/detached.hpp>
#include <asio/ip/v6_only.hpp>
#include <asio/read.hpp>
#include <asio/read_until.hpp>
#include <asio/steady_timer.hpp>
#include <asio/strand.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <array>
#include <tuple>
#include <fstream>
#include <iostream>
#include <sstream>
#include <syncstream>

namespace http {

using asio::ip::tcp;

namespace {

constexpr auto use_tuple = asio::as_tuple(asio::use_awaitable);

std::string to_string(const tcp::endpoint &ep) {
    std::ostringstream out;
    out << ep;
    return out.str();
}

// Writes a whole buffer; false if the client is gone.
asio::awaitable<bool> send(tcp::socket &socket, std::string_view data, const Options &options) {
    auto [ec, n] = co_await asio::async_write(socket, asio::buffer(data), asio::cancel_after(options.idle, use_tuple));
    co_return !ec;
}

// Streams a file in 64 KiB chunks: memory use does not depend on the file size.
// (Reading the file blocks this thread briefly; for local disks that is usual.
// Asio's stream_file avoids it, where io_uring is available.)
asio::awaitable<bool> send_file(tcp::socket &socket, std::ifstream &in, const Options &options) {
    std::array<char, 64 * 1024> chunk;
    while (in) {
        in.read(chunk.data(), chunk.size());
        const auto n = static_cast<std::size_t>(in.gcount());
        if (n == 0) {
            break;
        }
        if (!co_await send(socket, std::string_view(chunk.data(), n), options)) {
            co_return false;
        }
    }
    co_return true;
}

// Closing a socket that still has unread data makes the kernel send a reset
// (RST): a client still sending a body we refused (413) gets "Broken pipe" on
// its writes, and may never read our response (RFC 9112, section 9.6). So:
// stop sending (the client sees the end of the response), then read and
// discard what the client is still sending, for at most 2 s, before closing.
asio::awaitable<void> lingering_close(tcp::socket &socket) {
    asio::error_code ec;
    socket.shutdown(tcp::socket::shutdown_send, ec);
    std::array<char, 16 * 1024> sink;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!ec && std::chrono::steady_clock::now() < deadline) {
        std::size_t n = 0;
        std::tie(ec, n) = co_await socket.async_read_some(asio::buffer(sink), asio::cancel_after(std::chrono::seconds(2), use_tuple));
    }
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

asio::awaitable<void> session(tcp::socket socket, const Options &options, Stats &stats) {
    asio::error_code ignored;
    socket.set_option(tcp::no_delay(true), ignored);
    const std::string peer = to_string(socket.remote_endpoint(ignored));
    std::string buffer;  // bytes received and not yet consumed: may hold the next (pipelined) request

    while (true) {
        // 1. The head: everything up to the first empty line.
        auto [ec, head_size] = co_await asio::async_read_until(
            socket, asio::dynamic_buffer(buffer, options.max_head), "\r\n\r\n", asio::cancel_after(options.idle, use_tuple));
        if (ec) {
            if (ec == asio::error::not_found) {  // max_head bytes and no empty line
                Response r = error_response(431);
                r.set("Connection", "close").set("Content-Length", std::to_string(r.body.size()));
                if (co_await send(socket, r.head() + r.body, options)) {
                    co_await lingering_close(socket);
                }
            }
            co_return;  // eof, idle timeout (operation_aborted), reset: just close
        }
        ++stats.requests;

        Reply reply;
        bool keep_alive = false;
        std::string request_line = buffer.substr(0, buffer.find("\r\n"));
        auto parsed = parse_head(std::string_view(buffer).substr(0, head_size), options.max_body);
        if (!parsed) {
            reply.response = error_response(parsed.error().status);
            // After a malformed head we cannot know where the next request starts.
        } else {
            Request &req = *parsed;
            // 2. The body, if any: exactly Content-Length bytes after the head.
            if (const std::size_t total = head_size + req.content_length; buffer.size() < total) {
                auto [bec, bn] = co_await asio::async_read(socket, asio::dynamic_buffer(buffer),
                                                           asio::transfer_exactly(total - buffer.size()),
                                                           asio::cancel_after(options.idle, use_tuple));
                if (bec) {
                    co_return;
                }
            }
            req.body = buffer.substr(head_size, req.content_length);
            buffer.erase(0, head_size + req.content_length);

            // 3. The answer.
            reply = handle(req, options, stats);
            keep_alive = req.keep_alive();
            if (keep_alive && req.minor_version == 0) {
                reply.response.set("Connection", "keep-alive");  // HTTP/1.0 needs it said
            }
        }
        Response &r = reply.response;
        std::ifstream file;
        if (reply.file) {
            file.open(*reply.file, std::ios::binary);
            if (!file) {  // removed or unreadable since handle() looked at it
                r = error_response(404);
                reply.file.reset();
            }
        }
        if (!reply.file && r.status != 304 && !r.header("Content-Length")) {
            r.set("Content-Length", std::to_string(r.body.size()));
        }
        r.set("Date", http_date(std::chrono::system_clock::now()));
        r.set("Server", "httpd (C++ guide)");
        if (!keep_alive) {
            r.set("Connection", "close");
        }

        const bool send_body = !(parsed && parsed->method == "HEAD");  // HEAD: the same headers as GET, no body
        bool ok = co_await send(socket, r.head() + (send_body ? r.body : std::string()), options);
        if (ok && reply.file && send_body) {
            ok = co_await send_file(socket, file, options);
        }
        if (options.log) {
            std::osyncstream(std::clog) << peer << " \"" << request_line << "\" " << r.status << '\n';
        }
        if (!ok) {
            co_return;
        }
        if (!keep_alive) {
            if (!parsed) {
                co_await lingering_close(socket);  // the client may still be sending: a body we refused
            } else {
                socket.shutdown(tcp::socket::shutdown_send, ignored);
            }
            co_return;
        }
    }
}

asio::awaitable<void> accept_loop(tcp::acceptor &acceptor, const Options &options, Stats &stats) {
    while (true) {
        tcp::socket socket(asio::make_strand(acceptor.get_executor()));
        auto [ec] = co_await acceptor.async_accept(socket, use_tuple);
        if (ec == asio::error::operation_aborted) {
            co_return;
        }
        if (ec) {
            std::osyncstream(std::clog) << "httpd: accept: " << ec.message() << '\n';
            asio::steady_timer pause(co_await asio::this_coro::executor, std::chrono::milliseconds(100));
            co_await pause.async_wait(use_tuple);
            continue;
        }
        ++stats.connections;
        const auto ex = socket.get_executor();
        asio::co_spawn(ex, session(std::move(socket), options, stats), asio::detached);
    }
}

} // namespace http
