// httpd: a static file server with a small JSON API, on Asio coroutines.
//   httpd [-H host] [-p port] [-r root] [-t idle-seconds] [-j threads] [-q]
#include "http/server.hpp"

#include <asio/co_spawn.hpp>
#include <asio/io_context.hpp>
#include <asio/signal_set.hpp>
#include <asio/strand.hpp>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <syncstream>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
[[noreturn]] void usage() {
    std::cerr << "usage: httpd [-H host] [-p port] [-r root] [-t idle-seconds] [-j threads] [-q]\n";
    std::exit(2);
}
} // namespace

int main(int argc, char **argv) {
    std::string host, root = ".";
    int port = 8080, idle = 15, threads = 1;
    http::Options options;
    for (int opt; (opt = ::getopt(argc, argv, "H:p:r:t:j:q")) != -1;) {
        try {
            switch (opt) {
            case 'H': host = optarg; break;
            case 'p': port = std::stoi(optarg); break;
            case 'r': root = optarg; break;
            case 't': idle = std::stoi(optarg); break;
            case 'j': threads = std::stoi(optarg); break;
            case 'q': options.log = false; break;
            default: usage();
            }
        } catch (const std::exception &) {
            usage();
        }
    }
    if (optind != argc || port < 0 || port > 65535 || idle <= 0 || threads <= 0 || threads > 256) {
        usage();
    }
    options.idle = std::chrono::seconds(idle);
    std::error_code ec;
    options.root = std::filesystem::canonical(root, ec);  // resolve() compares against the canonical root
    if (ec || !std::filesystem::is_directory(options.root)) {
        std::cerr << "httpd: " << root << ": not a directory\n";
        return 1;
    }

    http::Stats stats;  // outlives the io_context, and so every session
    try {
        asio::io_context ctx(threads);
        auto control = asio::make_strand(ctx);
        auto acceptor = http::make_acceptor(control, host, static_cast<std::uint16_t>(port));
        std::cout << "serving " << options.root.string() << " on " << acceptor.local_endpoint() << '\n' << std::flush;

        asio::signal_set signals(control, SIGINT, SIGTERM);
        signals.async_wait([&](const asio::error_code &e, int) {
            if (!e) {
                acceptor.close();
                ctx.stop();
            }
        });
        asio::co_spawn(control, http::accept_loop(acceptor, options, stats), [](std::exception_ptr e) {
            if (e) {
                std::rethrow_exception(e);
            }
        });
        std::vector<std::jthread> pool;
        for (int i = 1; i < threads; ++i) {
            pool.emplace_back([&ctx] { ctx.run(); });
        }
        ctx.run();
    } catch (const std::exception &e) {
        std::cerr << "httpd: " << e.what() << '\n';
        return 1;
    }
    std::clog << "httpd: stopped after " << stats.connections << " connection(s), " << stats.requests << " request(s)\n";
}
