// The chat server: each connection is a Session with two coroutines on one
// strand, a reader and a writer, and a bounded queue of outgoing lines.
#pragma once

#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/ssl/context.hpp>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

#include "chat/hub.hpp"

namespace chat {

struct Options {
    std::chrono::milliseconds handshake_timeout{std::chrono::seconds(10)};
    std::chrono::milliseconds idle{std::chrono::minutes(30)};
    std::chrono::milliseconds write_timeout{std::chrono::seconds(10)};
    std::size_t max_queued_bytes = 256 * 1024;  // past this, a client that does not read is disconnected
    bool log = true;
};

struct Stats {
    std::atomic<unsigned long> connections = 0;
    std::atomic<unsigned long> logins = 0;
    std::atomic<unsigned long> refused = 0;  // failed handshakes, duplicate names
    std::atomic<unsigned long> too_slow = 0;
    std::atomic<unsigned long> lines = 0;
};

asio::ip::tcp::acceptor make_acceptor(const asio::any_io_executor &ex, const std::string &host, std::uint16_t port);
asio::awaitable<void> accept_loop(asio::ip::tcp::acceptor &acceptor, asio::ssl::context &ctx, Hub &hub,
                                  const Options &options, Stats &stats);

} // namespace chat
