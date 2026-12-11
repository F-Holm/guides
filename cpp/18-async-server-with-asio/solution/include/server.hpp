// The asynchronous key-value server: one coroutine per connection, all of
// them multiplexed on the threads that run one asio::io_context.
#pragma once

#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/ip/tcp.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

#include "kv.hpp"

namespace kvasync {

struct Options {
    std::chrono::milliseconds idle{std::chrono::minutes(5)};  // disconnect a client silent for this long
    std::size_t max_line = 64 * 1024;
    bool log = true;  // one line per connection on stderr
};

struct Stats {
    std::atomic<unsigned long> accepted = 0;
    std::atomic<unsigned long> active = 0;
};

// Binds host:port ("" = every address, IPv6 and IPv4; port 0 = a free port).
asio::ip::tcp::acceptor make_acceptor(const asio::any_io_executor &ex, const std::string &host, std::uint16_t port);

// Serves one client until it quits, disconnects, times out or errs.
// The references must outlive the coroutine: see the theory.
asio::awaitable<void> session(asio::ip::tcp::socket socket, kv::Store &store, const Options &options, Stats &stats);

// Accepts clients until the acceptor is closed, spawning one session each,
// each on its own strand (so it is safe when several threads run the io_context).
asio::awaitable<void> accept_loop(asio::ip::tcp::acceptor &acceptor, kv::Store &store, const Options &options,
                                  Stats &stats);

std::string to_string(const asio::ip::tcp::endpoint &ep);

} // namespace kvasync
