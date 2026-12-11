#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <print>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <vector>

#include "net/kv.hpp"
#include "net/socket.hpp"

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

// Runs f; true if it threw a std::system_error with the given errno.
template <typename F>
bool throws_errno(F f, std::errc expected) {
    try {
        f();
    } catch (const std::system_error &e) {
        return e.code() == expected;
    }
    return false;
}

bool is_open(int fd) { return ::fcntl(fd, F_GETFD) != -1; }

int open_fd_count() {
    int n = 0;
    for ([[maybe_unused]] const auto &entry : std::filesystem::directory_iterator("/proc/self/fd")) {
        ++n;
    }
    return n;
}

// A connected pair: client and server ends of one TCP connection over loopback.
struct Pair {
    net::TcpListener listener = net::TcpListener::bind("127.0.0.1", 0);
    net::TcpStream client = net::TcpStream::connect("127.0.0.1", listener.port());
    net::TcpStream server = listener.accept();
};

void socket_ownership() {
    net::Socket empty;
    CHECK(!empty && empty.fd() == -1);

    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    {
        net::Socket a(fd);
        CHECK(a && a.fd() == fd);
        net::Socket b(std::move(a));  // ownership moves; a no longer closes it
        CHECK(!a && b.fd() == fd);    // NOLINT(bugprone-use-after-move): checking the moved-from state is the point
        CHECK(is_open(fd));
    }
    CHECK(!is_open(fd));  // closed exactly once, by b's destructor

    const int fd1 = ::socket(AF_INET, SOCK_STREAM, 0);
    const int fd2 = ::socket(AF_INET, SOCK_STREAM, 0);
    net::Socket x(fd1), y(fd2);
    x = std::move(y);  // closes x's old descriptor, takes y's
    CHECK(!is_open(fd1) && is_open(fd2) && x.fd() == fd2 && !y);  // NOLINT(bugprone-use-after-move)
    auto &self = x;
    x = std::move(self);  // self-move-assignment keeps the descriptor
    CHECK(x.fd() == fd2 && is_open(fd2));
    x.reset();
    CHECK(!x && !is_open(fd2));
}

void connect_and_exchange() {
    Pair p;
    CHECK(p.listener.port() != 0);
    CHECK(net::peer_address(p.client.socket()) == net::local_address(p.server.socket()));
    CHECK(net::local_address(p.client.socket()).starts_with("127.0.0.1:"));

    p.client.send_all("hello\r\nwor");
    p.client.send_all("ld\n\nlast");
    p.client.shutdown_write();  // the server reads end of stream after "last"
    CHECK(p.server.read_line() == "hello");  // '\r' removed
    CHECK(p.server.read_line() == "world");  // one line from two writes
    CHECK(p.server.read_line() == "");       // an empty line is not the end
    CHECK(p.server.read_line() == "last");   // a final line without '\n'
    CHECK(p.server.read_line() == std::nullopt);
    p.server.send_all("reply\n");  // the other direction is still open
    CHECK(p.client.read_line() == "reply");
}

void dual_stack() {
    // The wildcard listener accepts IPv4 and, when the host has IPv6, IPv6 clients.
    auto any = net::TcpListener::bind("", 0);
    auto v4 = net::TcpStream::connect("127.0.0.1", any.port());
    auto accepted = any.accept();
    CHECK(net::peer_address(accepted.socket()).starts_with("[::ffff:127.0.0.1]:"));
    auto by_name = net::TcpStream::connect("localhost", any.port());
    (void)any.accept();
}

void large_transfer() {
    // 8 MiB does not fit in the socket buffers: send_all must loop over partial
    // writes, while another thread reads.
    Pair p;
    const std::string data(8 << 20, 'x');
    std::jthread writer([&] {
        p.client.send_all(data + "\n");
    });
    const auto line = p.server.read_line(16 << 20);
    CHECK(line && line->size() == data.size());
}

void errors() {
    std::uint16_t free_port = 0;
    {
        auto l = net::TcpListener::bind("127.0.0.1", 0);
        free_port = l.port();
    }  // closed: nothing listens there now
    CHECK(throws_errno([&] { net::TcpStream::connect("127.0.0.1", free_port); }, std::errc::connection_refused));

    auto taken = net::TcpListener::bind("127.0.0.1", 0);
    CHECK(throws_errno([&] { net::TcpListener::bind("127.0.0.1", taken.port()); }, std::errc::address_in_use));

    bool resolve_failed = false;
    try {
        net::TcpStream::connect("no such host", 80);  // invalid name: fails without any DNS query
    } catch (const std::runtime_error &e) {
        resolve_failed = std::string(e.what()).starts_with("resolve no such host: ");
    }
    CHECK(resolve_failed);

    {
        Pair p;
        p.server.set_timeout(50ms);
        const auto start = std::chrono::steady_clock::now();
        CHECK(throws_errno([&] { (void)p.server.read_line(); }, std::errc::resource_unavailable_try_again));
        CHECK(std::chrono::steady_clock::now() - start >= 40ms);
    }
    {
        Pair p;
        p.client.send_all(std::string(100, 'a'));  // no newline
        CHECK(throws_errno([&] { (void)p.server.read_line(64); }, std::errc::message_size));
    }
    {
        // Writing to a connection the peer closed: EPIPE (or ECONNRESET), never
        // a SIGPIPE that would kill the test (MSG_NOSIGNAL).
        Pair p;
        { net::TcpStream gone = std::move(p.server); }
        bool failed = false;
        try {
            for (int i = 0; i < 100; ++i) {
                p.client.send_all(std::string(4096, 'z'));
                std::this_thread::sleep_for(1ms);
            }
        } catch (const std::system_error &e) {
            failed = e.code() == std::errc::broken_pipe || e.code() == std::errc::connection_reset;
        }
        CHECK(failed);
    }
}

void shutdown_unblocks_accept() {
    auto l = net::TcpListener::bind("127.0.0.1", 0);
    std::atomic<bool> threw = false;
    std::jthread t([&] {
        try {
            (void)l.accept();
        } catch (const std::system_error &) {
            threw = true;
        }
    });
    std::this_thread::sleep_for(50ms);  // let it block in accept()
    l.shutdown();
    t.join();
    CHECK(threw);
}

void no_descriptor_leaks() {
    const int before = open_fd_count();
    int bind_failures = 0;
    for (int i = 0; i < 50; ++i) {
        Pair p;
        p.client.send_all("x\n");
        (void)p.server.read_line();
        try {
            net::TcpListener::bind("127.0.0.1", p.listener.port());  // throws: the socket it made must still close
        } catch (const std::system_error &) {
            ++bind_failures;
        }
    }
    CHECK(bind_failures == 50);
    CHECK(open_fd_count() == before);
}

void protocol() {
    kv::Store s;
    CHECK(kv::handle(s, "GET a").text == "NOT_FOUND");
    CHECK(kv::handle(s, "SET a 1").text == "OK");
    CHECK(kv::handle(s, "SET  b   two words ").text == "OK");
    CHECK(kv::handle(s, "GET a").text == "VALUE 1");
    CHECK(kv::handle(s, "GET b").text == "VALUE two words ");  // the value is the rest of the line
    CHECK(kv::handle(s, "SET a 3").text == "OK");
    CHECK(kv::handle(s, "GET a").text == "VALUE 3");
    CHECK(kv::handle(s, "KEYS").text == "KEYS a b");
    CHECK(kv::handle(s, "DEL a").text == "DELETED");
    CHECK(kv::handle(s, "DEL a").text == "NOT_FOUND");
    CHECK(kv::handle(s, "KEYS").text == "KEYS b");
    CHECK(kv::handle(s, "").text == "ERR empty command");
    CHECK(kv::handle(s, "   ").text == "ERR empty command");
    CHECK(kv::handle(s, "SET a").text == "ERR usage: SET key value");
    CHECK(kv::handle(s, "GET").text == "ERR usage: GET key");
    CHECK(kv::handle(s, "GET a b").text == "ERR usage: GET key");
    CHECK(kv::handle(s, "get a").text == "ERR unknown command 'get'");
    const auto bye = kv::handle(s, "QUIT");
    CHECK(bye.text == "BYE" && bye.close);
    CHECK(!kv::handle(s, "KEYS").close);
}

void concurrent_store() {
    kv::Store s;
    {
        std::vector<std::jthread> threads;
        threads.reserve(4);
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&s, t] {
                for (int i = 0; i < 500; ++i) {
                    s.set("k" + std::to_string(t) + "-" + std::to_string(i), "v");
                    (void)s.get("k0-0");
                    (void)s.keys().size();
                }
            });
        }
    }
    CHECK(s.keys().size() == 2000);
}

} // namespace

int main() {
    socket_ownership();
    connect_and_exchange();
    dual_stack();
    large_transfer();
    errors();
    shutdown_unblocks_accept();
    no_descriptor_leaks();
    protocol();
    concurrent_store();
    if (failures == 0) {
        std::println("test_net: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
