// chatd: a multi-room chat server over TLS 1.3. Users authenticate with client
// certificates: the certificate's common name is the user name.
//   chatd -c CERT -k KEY -a CLIENT_CA [-H host] [-p port] [-j threads] [-q]
#include "chat/hub.hpp"
#include "chat/server.hpp"
#include "chat/tls.hpp"

#include <asio/co_spawn.hpp>
#include <asio/io_context.hpp>
#include <asio/signal_set.hpp>
#include <asio/steady_timer.hpp>
#include <asio/strand.hpp>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
[[noreturn]] void usage() {
    std::cerr << "usage: chatd -c CERT -k KEY -a CLIENT_CA [-H host] [-p port] [-j threads] [-q]\n";
    std::exit(2);
}
} // namespace

int main(int argc, char **argv) {
    std::string cert, key, client_ca, host;
    int port = 6697, threads = 1;
    chat::Options options;
    for (int opt; (opt = ::getopt(argc, argv, "c:k:a:H:p:j:q")) != -1;) {
        try {
            switch (opt) {
            case 'c': cert = optarg; break;
            case 'k': key = optarg; break;
            case 'a': client_ca = optarg; break;
            case 'H': host = optarg; break;
            case 'p': port = std::stoi(optarg); break;
            case 'j': threads = std::stoi(optarg); break;
            case 'q': options.log = false; break;
            default: usage();
            }
        } catch (const std::exception &) {
            usage();
        }
    }
    if (optind != argc || cert.empty() || key.empty() || client_ca.empty() || port < 0 || port > 65535 || threads < 1 ||
        threads > 256) {
        usage();
    }

    // Declared before the io_context: destroyed after every session that uses them.
    chat::Hub hub;
    chat::Stats stats;
    try {
        asio::ssl::context ctx = chat::server_context(cert, key, client_ca);
        asio::io_context io(threads);
        auto control = asio::make_strand(io);
        auto acceptor = chat::make_acceptor(control, host, static_cast<std::uint16_t>(port));
        std::cout << "listening on " << acceptor.local_endpoint() << '\n' << std::flush;

        // On a signal: stop accepting, tell everyone, give the writers a moment
        // to send it, then stop.
        asio::signal_set signals(control, SIGINT, SIGTERM);
        asio::steady_timer grace(control);
        signals.async_wait([&](const asio::error_code &ec, int) {
            if (ec) {
                return;
            }
            acceptor.close();
            hub.announce("* server shutting down");
            grace.expires_after(std::chrono::milliseconds(300));
            grace.async_wait([&](const asio::error_code &) { io.stop(); });
        });
        asio::co_spawn(control, chat::accept_loop(acceptor, ctx, hub, options, stats), [](const std::exception_ptr &e) {
            if (e) {
                std::rethrow_exception(e);
            }
        });
        std::vector<std::jthread> pool;
        for (int i = 1; i < threads; ++i) {
            pool.emplace_back([&io] { io.run(); });
        }
        io.run();
    } catch (const std::exception &e) {
        std::cerr << "chatd: " << e.what() << '\n';
        return 1;
    }
    std::clog << "chatd: stopped: " << stats.connections << " connection(s), " << stats.logins << " login(s), "
              << stats.refused << " refused, " << stats.too_slow << " too slow, " << stats.lines << " line(s)\n";
}
