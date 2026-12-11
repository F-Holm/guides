#include "bench.hpp"

#include <asio/co_spawn.hpp>
#include <asio/connect.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/read_until.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <exception>
#include <string_view>

namespace kvasync {

using asio::ip::tcp;

namespace {

// Reads one line (without '\n') from socket, keeping extra bytes in buffer.
asio::awaitable<std::string> read_line(tcp::socket &socket, std::string &buffer) {
    const std::size_t n = co_await asio::async_read_until(socket, asio::dynamic_buffer(buffer), '\n', asio::use_awaitable);
    std::string line = buffer.substr(0, n - 1);
    buffer.erase(0, n);
    co_return line;
}

// Exceptions style: any failure throws asio::system_error out of the coroutine.
asio::awaitable<void> client(tcp::resolver::results_type endpoints, int id, int rounds, BenchResult &result) {
    tcp::socket socket(co_await asio::this_coro::executor);
    co_await asio::async_connect(socket, endpoints, asio::use_awaitable);
    std::string buffer;
    for (int i = 0; i < rounds; ++i) {
        const std::string key = "bench-" + std::to_string(id) + "-" + std::to_string(i % 8);
        const std::string value = std::to_string(i);
        const std::string request = "SET " + key + " " + value + "\nGET " + key + "\n";  // pipelined
        co_await asio::async_write(socket, asio::buffer(request), asio::use_awaitable);
        const std::string set_reply = co_await read_line(socket, buffer);
        const std::string get_reply = co_await read_line(socket, buffer);
        result.requests += 2;
        if (set_reply != "OK" || get_reply != "VALUE " + value) {
            ++result.errors;
            if (result.first_error.empty()) {
                result.first_error = "unexpected reply: '" + set_reply + "', '" + get_reply + "'";
            }
            co_return;
        }
    }
}

} // namespace

BenchResult run_bench(const std::string &host, std::uint16_t port, int connections, int rounds) {
    asio::io_context ctx(1);  // one thread: BenchResult needs no synchronization
    BenchResult result;
    tcp::resolver resolver(ctx);
    const auto endpoints = resolver.resolve(host, std::to_string(port));  // throws on an unknown host
    const auto start = std::chrono::steady_clock::now();
    for (int id = 0; id < connections; ++id) {
        asio::co_spawn(ctx, client(endpoints, id, rounds, result), [&result](std::exception_ptr e) {
            if (!e) {
                return;
            }
            ++result.errors;
            try {
                std::rethrow_exception(e);
            } catch (const std::exception &ex) {
                if (result.first_error.empty()) {
                    result.first_error = ex.what();
                }
            }
        });
    }
    ctx.run();  // returns when every client coroutine has finished
    result.elapsed = std::chrono::steady_clock::now() - start;
    return result;
}

} // namespace kvasync
