// kvasync: the key-value server of exercise 17, asynchronous.
//   kvasync [-H host] [-p port] [-t idle-seconds] [-j threads] [-q]
// Prints "listening on ADDRESS" on stdout; SIGINT or SIGTERM stops it.
#include "kv.hpp"
#include "server.hpp"

#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/io_context.hpp>
#include <asio/signal_set.hpp>
#include <asio/strand.hpp>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <syncstream>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
[[noreturn]] void usage() {
    std::cerr << "usage: kvasync [-H host] [-p port] [-t idle-seconds] [-j threads] [-q]\n";
    std::exit(2);
}
} // namespace

int main(int argc, char **argv) {
    std::string host;
    int port = 7878, idle = 300, threads = 1;
    kvasync::Options options;
    for (int opt; (opt = ::getopt(argc, argv, "H:p:t:j:q")) != -1;) {
        try {
            switch (opt) {
            case 'H': host = optarg; break;
            case 'p': port = std::stoi(optarg); break;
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

    // Declared before the io_context, so destroyed after it: destroying the
    // io_context destroys the suspended coroutines, which refer to these.
    kv::Store store;
    kvasync::Stats stats;
    try {
        asio::io_context ctx(threads);  // a concurrency hint: how many threads will call run()

        // The acceptor and the signal handler share a strand, so that closing the
        // acceptor never runs concurrently with the accept loop that uses it.
        auto control = asio::make_strand(ctx);
        auto acceptor = kvasync::make_acceptor(control, host, static_cast<std::uint16_t>(port));
        std::cout << "listening on " << kvasync::to_string(acceptor.local_endpoint()) << '\n' << std::flush;

        asio::signal_set signals(control, SIGINT, SIGTERM);
        signals.async_wait([&](const asio::error_code &ec, int sig) {
            if (ec) {
                return;
            }
            std::osyncstream(std::clog) << "kvasync: " << (sig == SIGINT ? "SIGINT" : "SIGTERM") << ", shutting down\n";
            acceptor.close();  // the accept loop ends
            ctx.stop();        // run() returns in every thread, even with clients connected
        });

        asio::co_spawn(control, kvasync::accept_loop(acceptor, store, options, stats), [](std::exception_ptr e) {
            if (e) {
                std::rethrow_exception(e);  // a bug: let run() throw it
            }
        });

        std::vector<std::jthread> pool;
        for (int i = 1; i < threads; ++i) {
            pool.emplace_back([&ctx] { ctx.run(); });
        }
        ctx.run();
        pool.clear();  // joins the other threads
        const unsigned long open = stats.active;
        std::clog << "kvasync: stopped after " << stats.accepted << " connection(s); closing " << open
                  << " still open\n";
    } catch (const std::exception &e) {  // a failed bind, a bad host
        std::cerr << "kvasync: " << e.what() << '\n';
        return 1;
    }
    // ctx was destroyed at the end of the try block: every suspended session's
    // coroutine frame was destroyed with it, closing its socket.
    return stats.active == 0 ? 0 : 1;
}
