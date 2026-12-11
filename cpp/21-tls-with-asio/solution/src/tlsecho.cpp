// tlsecho: a TLS 1.3 echo server; with -a, clients must present a certificate.
//   tlsecho -c CERT -k KEY [-a CLIENT_CA] [-H host] [-p port] [-q]
#include "tls/tls.hpp"

#include <asio/co_spawn.hpp>
#include <asio/io_context.hpp>
#include <asio/signal_set.hpp>
#include <asio/strand.hpp>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <unistd.h>

namespace {
[[noreturn]] void usage() {
    std::cerr << "usage: tlsecho -c CERT -k KEY [-a CLIENT_CA] [-H host] [-p port] [-q]\n";
    std::exit(2);
}
} // namespace

int main(int argc, char **argv) {
    tls::ServerConfig config;
    tls::Options options;
    std::string host;
    int port = 8443;
    for (int opt; (opt = ::getopt(argc, argv, "c:k:a:H:p:q")) != -1;) {
        try {
            switch (opt) {
            case 'c': config.certificate = optarg; break;
            case 'k': config.private_key = optarg; break;
            case 'a': config.client_ca = optarg; break;
            case 'H': host = optarg; break;
            case 'p': port = std::stoi(optarg); break;
            case 'q': options.log = false; break;
            default: usage();
            }
        } catch (const std::exception &) {
            usage();
        }
    }
    if (optind != argc || config.certificate.empty() || config.private_key.empty() || port < 0 || port > 65535) {
        usage();
    }
    tls::Stats stats;
    try {
        asio::ssl::context ctx = tls::make_server_context(config);  // outlives the io_context: sessions use it
        asio::io_context io;
        auto control = asio::make_strand(io);
        auto acceptor = tls::make_acceptor(control, host, static_cast<std::uint16_t>(port));
        std::cout << "listening on " << acceptor.local_endpoint() << (config.client_ca ? " (client certificates required)" : "")
                  << '\n' << std::flush;
        asio::signal_set signals(control, SIGINT, SIGTERM);
        signals.async_wait([&](const asio::error_code &ec, int) {
            if (!ec) {
                acceptor.close();
                io.stop();
            }
        });
        asio::co_spawn(control, tls::accept_loop(acceptor, ctx, options, stats), [](std::exception_ptr e) {
            if (e) {
                std::rethrow_exception(e);
            }
        });
        io.run();
    } catch (const std::exception &e) {  // a missing file, a key that does not match, a bind error
        std::cerr << "tlsecho: " << e.what() << '\n';
        return 1;
    }
    std::clog << "tlsecho: " << stats.handshakes << " handshake(s), " << stats.failed_handshakes << " failed, "
              << stats.lines << " line(s)\n";
}
