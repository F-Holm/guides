#include <asio/co_spawn.hpp>
#include <asio/connect.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/post.hpp>
#include <asio/read_until.hpp>
#include <asio/strand.hpp>
#include <asio/write.hpp>
#include <chrono>
#include <cstdlib>
#include <exception>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "bench.hpp"
#include "kv.hpp"
#include "server.hpp"

using asio::ip::tcp;
using namespace std::chrono_literals;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

// kvasync's main(), as an object: a server on a free port, run by `threads` threads.
class TestServer {
public:
    explicit TestServer(kvasync::Options options, int threads = 1) : options_(options) {
        ctx_.emplace(threads);
        auto control = asio::make_strand(*ctx_);
        acceptor_.emplace(kvasync::make_acceptor(control, "127.0.0.1", 0));
        port_ = acceptor_->local_endpoint().port();
        asio::co_spawn(control, kvasync::accept_loop(*acceptor_, store_, options_, stats_),
                       [](std::exception_ptr e) { if (e) std::rethrow_exception(e); });
        for (int i = 0; i < threads; ++i) {
            threads_.emplace_back([this] { ctx_->run(); });
        }
    }
    ~TestServer() { stop(); }
    TestServer(const TestServer &) = delete;
    TestServer &operator=(const TestServer &) = delete;

    // Closes the acceptor (on its strand), stops every thread, then destroys the
    // io_context, and with it every suspended session.
    void stop() {
        if (!ctx_) {
            return;
        }
        asio::post(acceptor_->get_executor(), [this] { acceptor_->close(); });
        ctx_->stop();
        threads_.clear();
        acceptor_.reset();
        ctx_.reset();
    }

    std::uint16_t port() const { return port_; }
    kvasync::Stats &stats() { return stats_; }

private:
    kv::Store store_;
    kvasync::Stats stats_;
    kvasync::Options options_;
    std::optional<asio::io_context> ctx_;
    std::optional<tcp::acceptor> acceptor_;
    std::vector<std::jthread> threads_;
    std::uint16_t port_ = 0;
};

// A blocking client: Asio's synchronous API, no io_context::run() needed.
class Client {
public:
    explicit Client(std::uint16_t port) { socket_.connect({asio::ip::make_address("127.0.0.1"), port}); }
    void send(std::string_view data) { asio::write(socket_, asio::buffer(data)); }
    std::optional<std::string> line() {
        asio::error_code ec;
        const std::size_t n = asio::read_until(socket_, asio::dynamic_buffer(buffer_), '\n', ec);
        if (ec) {
            return std::nullopt;  // eof: the server closed the connection
        }
        std::string l = buffer_.substr(0, n - 1);
        buffer_.erase(0, n);
        return l;
    }

private:
    asio::io_context ctx_;
    tcp::socket socket_{ctx_};
    std::string buffer_;
};

kvasync::Options quiet() {
    kvasync::Options o;
    o.log = false;
    return o;
}

// Polls until pred() is true or the timeout expires.
template <typename Pred>
bool eventually(Pred pred, std::chrono::milliseconds timeout = 2s) {
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (!pred()) {
        if (std::chrono::steady_clock::now() > end) {
            return false;
        }
        std::this_thread::sleep_for(5ms);
    }
    return true;
}

void protocol_over_the_network() {
    TestServer server(quiet());
    Client c(server.port());
    c.send("SET a 1\r\nGET a\nGE");  // CRLF, pipelining, and a command split across writes
    CHECK(c.line() == "OK");
    CHECK(c.line() == "VALUE 1");
    c.send("T b\nKEYS\n");
    CHECK(c.line() == "NOT_FOUND");
    CHECK(c.line() == "KEYS a");
    Client other(server.port());  // the store is shared
    other.send("GET a\nQUIT\n");
    CHECK(other.line() == "VALUE 1");
    CHECK(other.line() == "BYE");
    CHECK(other.line() == std::nullopt);
    CHECK(server.stats().accepted == 2);
}

void many_clients(int threads) {
    TestServer server(quiet(), threads);
    const auto r = kvasync::run_bench("127.0.0.1", server.port(), 200, 20);
    CHECK(r.errors == 0);
    CHECK(r.requests == 200 * 20 * 2);
    CHECK(server.stats().accepted == 200);
    CHECK(eventually([&] { return server.stats().active == 0; }));
}

void idle_timeout() {
    auto o = quiet();
    o.idle = 200ms;
    TestServer server(o);
    Client c(server.port());
    c.send("SET a 1\n");
    CHECK(c.line() == "OK");
    const auto start = std::chrono::steady_clock::now();
    CHECK(c.line() == std::nullopt);  // closed by the server after 200 ms of silence
    const auto waited = std::chrono::steady_clock::now() - start;
    CHECK(waited >= 150ms && waited < 2s);
    CHECK(eventually([&] { return server.stats().active == 0; }));
}

void line_too_long() {
    auto o = quiet();
    o.max_line = 1024;
    TestServer server(o);
    Client c(server.port());
    c.send(std::string(2000, 'x'));
    CHECK(c.line() == "ERR line too long");
    CHECK(c.line() == std::nullopt);
}

void stop_with_clients_connected() {
    TestServer server(quiet(), 2);
    Client a(server.port()), b(server.port());
    a.send("KEYS\n");
    CHECK(a.line() == "KEYS");
    b.send("KEYS\n");
    CHECK(b.line() == "KEYS");
    CHECK(server.stats().active == 2);
    server.stop();  // destroys the io_context: both suspended sessions are destroyed
    CHECK(server.stats().active == 0);
    CHECK(a.line() == std::nullopt);  // and their sockets closed
    CHECK(b.line() == std::nullopt);
}

void bench_errors() {
    std::uint16_t port = 0;
    {
        TestServer server(quiet());
        port = server.port();
    }
    const auto r = kvasync::run_bench("127.0.0.1", port, 3, 1);
    CHECK(r.errors == 3 && r.requests == 0);
    CHECK(r.first_error == "Connection refused");
}

void protocol_unit() {
    kv::Store s;
    CHECK(kv::handle(s, "SET k v w").text == "OK");
    CHECK(kv::handle(s, "GET k").text == "VALUE v w");
    CHECK(kv::handle(s, "QUIT").close);
}

} // namespace

int main() {
    protocol_unit();
    protocol_over_the_network();
    many_clients(1);
    many_clients(4);
    idle_timeout();
    line_too_long();
    stop_with_clients_connected();
    bench_errors();
    if (failures == 0) {
        std::println("test_async: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
