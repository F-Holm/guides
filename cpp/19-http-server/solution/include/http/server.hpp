// The HTTP server on Asio: one coroutine per connection, several requests per
// connection (keep-alive), files streamed in chunks.
#pragma once

#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/ip/tcp.hpp>
#include <cstdint>
#include <string>

#include "http/handler.hpp"

namespace http {

asio::ip::tcp::acceptor make_acceptor(const asio::any_io_executor &ex, const std::string &host, std::uint16_t port);
asio::awaitable<void> session(asio::ip::tcp::socket socket, const Options &options, Stats &stats);
asio::awaitable<void> accept_loop(asio::ip::tcp::acceptor &acceptor, const Options &options, Stats &stats);

} // namespace http
