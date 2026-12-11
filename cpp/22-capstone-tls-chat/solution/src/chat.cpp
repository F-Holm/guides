// chat: an interactive client for chatd. Lines typed on stdin go to the
// server; lines from the server are printed as they arrive.
//   chat -C CA -c CERT -K KEY HOST PORT
// At the end of stdin it sends /quit, and exits when the server closes.
#include "chat/tls.hpp"

#include <asio/as_tuple.hpp>
#include <asio/co_spawn.hpp>
#include <asio/connect.hpp>
#include <asio/io_context.hpp>
#include <asio/posix/stream_descriptor.hpp>
#include <asio/read_until.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

using asio::ip::tcp;
using Stream = asio::ssl::stream<tcp::socket>;
constexpr auto use_tuple = asio::as_tuple(asio::use_awaitable);

bool failed = false;

// Prints every line from the server until it closes the connection.
asio::awaitable<void> print_incoming(Stream &stream) {
    std::string buffer;
    while (true) {
        auto [ec, n] = co_await asio::async_read_until(stream, asio::dynamic_buffer(buffer), '\n', use_tuple);
        if (ec) {
            if (ec == asio::ssl::error::stream_truncated) {
                // No close_notify: the server dropped us (too slow, or shutting down).
                std::cerr << "chat: connection closed by the server\n";
            } else if (ec != asio::error::eof) {
                std::cerr << "chat: " << ec.message() << '\n';
                failed = true;  // such as an alert: the server refused our certificate
            }
            co_return;
        }
        std::cout << std::string_view(buffer.data(), n) << std::flush;
        buffer.erase(0, n);
    }
}

asio::awaitable<void> send(Stream &stream, const std::string &line) {
    co_await asio::async_write(stream, asio::buffer(line + "\n"), use_tuple);
}

// Sends every line of stdin, then /quit. A terminal or a pipe is read
// asynchronously; a regular file cannot be (epoll refuses regular files), so it
// is read with ordinary blocking reads, which never wait long on a disk.
asio::awaitable<void> send_outgoing(Stream &stream) {
    struct stat st{};
    if (::fstat(STDIN_FILENO, &st) == 0 && S_ISREG(st.st_mode)) {
        for (std::string line; std::getline(std::cin, line);) {
            co_await send(stream, line);
        }
    } else {
        asio::posix::stream_descriptor in(stream.get_executor(), ::dup(STDIN_FILENO));
        std::string buffer;
        while (true) {
            auto [ec, n] = co_await asio::async_read_until(in, asio::dynamic_buffer(buffer), '\n', use_tuple);
            if (ec) {
                break;  // end of input
            }
            co_await send(stream, buffer.substr(0, n - 1));
            buffer.erase(0, n);
        }
    }
    co_await send(stream, "/quit");
}

} // namespace

int main(int argc, char **argv) {
    std::string ca, cert, key;
    for (int opt; (opt = ::getopt(argc, argv, "C:c:K:")) != -1;) {
        switch (opt) {
        case 'C': ca = optarg; break;
        case 'c': cert = optarg; break;
        case 'K': key = optarg; break;
        default: break;
        }
    }
    if (argc - optind != 2 || ca.empty() || cert.empty() || key.empty()) {
        std::cerr << "usage: chat -C CA -c CERT -K KEY HOST PORT\n";
        return 2;
    }
    const std::string host = argv[optind], port = argv[optind + 1];
    try {
        asio::io_context io;
        auto ctx = chat::client_context(ca, cert, key);
        Stream stream(io, ctx);
        chat::expect_host(stream, host);
        tcp::resolver resolver(io);
        asio::connect(stream.lowest_layer(), resolver.resolve(host, port));
        stream.lowest_layer().set_option(tcp::no_delay(true));
        stream.handshake(asio::ssl::stream_base::client);  // throws on a bad server certificate

        // Two coroutines on one thread: one prints, one sends. When the server
        // closes the connection, stop everything (the sender may still wait on stdin).
        asio::co_spawn(io, print_incoming(stream), [&](const std::exception_ptr &) { io.stop(); });
        asio::co_spawn(io, send_outgoing(stream), [](const std::exception_ptr &e) {
            if (e) {
                std::rethrow_exception(e);
            }
        });
        io.run();
    } catch (const std::exception &e) {
        std::cerr << "chat: " << e.what() << '\n';
        return 1;
    }
    return failed ? 1 : 0;
}
