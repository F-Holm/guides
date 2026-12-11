// Tests for the chat: the Hub's rules with fake members, then a real server
// in-process with TLS clients.   Usage: test_chat CERTS_DIR
#include <asio/co_spawn.hpp>
#include <asio/connect.hpp>
#include <asio/io_context.hpp>
#include <asio/post.hpp>
#include <asio/read_until.hpp>
#include <asio/strand.hpp>
#include <asio/write.hpp>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <print>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <vector>

#include "chat/hub.hpp"
#include "chat/server.hpp"
#include "chat/tls.hpp"

namespace fs = std::filesystem;
using asio::ip::tcp;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

fs::path certs;

// ---- The Hub alone ----

struct Fake : chat::Member {
    explicit Fake(std::string n) : name_(std::move(n)) {}
    const std::string &name() const override { return name_; }
    void deliver(std::string line) override { got.push_back(std::move(line)); }
    std::string last() const { return got.empty() ? "" : got.back(); }
    std::string name_;
    std::vector<std::string> got;
};

void hub_rules() {
    chat::Hub hub;
    auto a = std::make_shared<Fake>("alice"), b = std::make_shared<Fake>("bob");
    CHECK(hub.login(a) && hub.login(b));
    CHECK(a->last() == "* bob joined #lobby" && b->got.empty());  // newcomers are not told about themselves
    auto dup = std::make_shared<Fake>("alice");
    CHECK(!hub.login(dup));
    hub.logout(*dup);  // a refused duplicate must not log the original out
    CHECK(hub.users() == 2);

    CHECK(hub.handle(*b, "hi") == chat::Action::keep);
    CHECK(a->last() == "<bob> hi" && b->last() == "<bob> hi");
    hub.handle(*a, "/msg bob   psst, bob");
    CHECK(b->last() == "[private] <alice> psst, bob" && a->last() == "[private to bob] psst, bob");
    hub.handle(*a, "/msg carol hi");
    CHECK(a->last() == "! no such user: carol");
    hub.handle(*a, "/msg bob");
    CHECK(a->last() == "! usage: /msg user text");

    hub.handle(*a, "/join #dev");
    CHECK(a->last() == "* alice joined #dev" && b->last() == "* alice left #lobby");
    hub.handle(*a, "/join #dev");
    CHECK(a->last() == "! you are already in #dev");
    hub.handle(*a, "/join dev");
    CHECK(a->last().starts_with("! usage: /join #room"));
    hub.handle(*a, "secret plans");
    CHECK(a->last() == "<alice> secret plans" && b->last() == "* alice left #lobby");  // other rooms hear nothing
    hub.handle(*a, "/rooms");
    CHECK(a->last() == "* rooms: #dev(1) #lobby(1)");
    hub.handle(*b, "/who");
    CHECK(b->last() == "* in #lobby: bob");
    hub.handle(*b, "/frob");
    CHECK(b->last().starts_with("! unknown command /frob"));
    hub.handle(*b, std::string(1001, 'x'));
    CHECK(b->last().starts_with("! message too long"));
    CHECK(hub.handle(*b, "/quit") == chat::Action::quit);

    hub.logout(*a);  // the last member leaves: the room disappears
    hub.handle(*b, "/rooms");
    CHECK(b->last() == "* rooms: #lobby(1)");
    CHECK(hub.users() == 1);

    CHECK(chat::valid_room("#a") && chat::valid_room("#dev-2") && !chat::valid_room("#") && !chat::valid_room("#Dev") &&
          !chat::valid_room("#a b") && !chat::valid_room("#" + std::string(33, 'a')));
}

// ---- A real server ----

class TestServer {
public:
    explicit TestServer(const chat::Options &options)
        : ctx_(chat::server_context(certs / "server.pem", certs / "server.key", certs / "ca.pem")), options_(options) {
        auto control = asio::make_strand(io_);
        acceptor_.emplace(chat::make_acceptor(control, "127.0.0.1", 0));
        asio::co_spawn(control, chat::accept_loop(*acceptor_, ctx_, hub_, options_, stats_),
                       [](const std::exception_ptr &e) { if (e) std::rethrow_exception(e); });
        for (int i = 0; i < 4; ++i) {
            threads_.emplace_back([this] { io_.run(); });
        }
    }
    ~TestServer() {
        asio::post(acceptor_->get_executor(), [this] { acceptor_->close(); });
        io_.stop();
    }
    TestServer(const TestServer &) = delete;
    TestServer &operator=(const TestServer &) = delete;
    std::uint16_t port() const { return acceptor_->local_endpoint().port(); }
    chat::Stats &stats() { return stats_; }
    chat::Hub &hub() { return hub_; }

private:
    chat::Hub hub_;
    asio::ssl::context ctx_;
    chat::Options options_;
    chat::Stats stats_;
    asio::io_context io_;
    std::optional<tcp::acceptor> acceptor_;
    std::vector<std::jthread> threads_;  // declared last: joined first
};

// A blocking client. Reads give up after 5 s (SO_RCVTIMEO) instead of hanging the test.
class Client {
public:
    Client(std::uint16_t port, const std::string &user, int receive_buffer = 0)
        : ctx_(chat::client_context(certs / "ca.pem", certs / (user + ".pem"), certs / (user + ".key"))), stream_(io_, ctx_) {
        chat::expect_host(stream_, "localhost");
        auto &socket = stream_.lowest_layer();
        socket.open(tcp::v4());
        if (receive_buffer > 0) {
            socket.set_option(tcp::socket::receive_buffer_size(receive_buffer));  // before connect: sets the window
        }
        const timeval five{.tv_sec = 5, .tv_usec = 0};
        ::setsockopt(socket.native_handle(), SOL_SOCKET, SO_RCVTIMEO, &five, sizeof five);
        socket.connect(tcp::endpoint(asio::ip::make_address("127.0.0.1"), port));
        stream_.handshake(asio::ssl::stream_base::client);
    }
    void send(const std::string &line) { asio::write(stream_, asio::buffer(line + "\n")); }
    // The next line, or "<error: ...>" when the connection ends.
    std::string read() {
        asio::error_code ec;
        const std::size_t n = asio::read_until(stream_, asio::dynamic_buffer(buffer_), '\n', ec);
        if (ec) {
            return "<error: " + ec.message() + ">";
        }
        std::string line = buffer_.substr(0, n - 1);
        buffer_.erase(0, n);
        return line;
    }
    // Reads until a line that starts with prefix, and returns it.
    std::string read_until(const std::string &prefix) {
        for (std::string line = read();; line = read()) {
            if (line.starts_with(prefix) || line.starts_with("<error")) {
                return line;
            }
        }
    }

private:
    asio::io_context io_;
    asio::ssl::context ctx_;
    asio::ssl::stream<tcp::socket> stream_;
    std::string buffer_;
};

chat::Options quiet() {
    chat::Options o;
    o.log = false;
    return o;
}

void conversation() {
    TestServer server(quiet());
    Client alice(server.port(), "alice");
    CHECK(alice.read() == "* welcome, alice; you are in #lobby");
    Client bob(server.port(), "bob");
    CHECK(bob.read() == "* welcome, bob; you are in #lobby");
    CHECK(alice.read() == "* bob joined #lobby");
    bob.send("hello\r");  // telnet-style line ends are accepted
    CHECK(alice.read() == "<bob> hello" && bob.read() == "<bob> hello");
    alice.send("/msg bob hi");
    CHECK(bob.read() == "[private] <alice> hi");
    CHECK(alice.read() == "[private to bob] hi");

    Client again(server.port(), "alice");  // the name comes from the certificate: one connection per name
    CHECK(again.read() == "! alice is already connected");
    CHECK(again.read().starts_with("<error"));

    bob.send("/quit");
    CHECK(bob.read() == "* bye");
    CHECK(bob.read() == "<error: End of file>");  // after close_notify: a clean end
    CHECK(alice.read() == "* bob left #lobby");
    CHECK(server.stats().logins == 2 && server.stats().refused == 1);
}

void refused_clients() {
    TestServer server(quiet());
    bool refused = false;
    try {
        Client mallory(server.port(), "mallory");  // signed by a CA the server does not trust
        refused = mallory.read().find("unknown ca") != std::string::npos;
    } catch (const std::exception &e) {
        refused = std::string(e.what()).find("unknown ca") != std::string::npos;
    }
    CHECK(refused);
    CHECK(server.stats().refused == 1 && server.hub().users() == 0);
}

// A client that stops reading must not make the server buffer without limit.
void slow_reader() {
    chat::Options options = quiet();
    options.max_queued_bytes = std::size_t{64} * 1024;
    TestServer server(options);
    Client carol(server.port(), "carol", 4096);  // connects, then never reads
    Client alice(server.port(), "alice");
    alice.read();
    const std::string text(900, 'z');
    int sent = 0;
    // Alice reads her own echo after each line, so only carol falls behind.
    // The kernel's socket buffers absorb the first megabytes; then the queue grows.
    while (server.stats().too_slow == 0 && sent < 50000) {
        alice.send(text);
        alice.read_until("<alice>");
        ++sent;
    }
    CHECK(server.stats().too_slow == 1);
    CHECK(alice.read_until("* carol left") == "* carol left #lobby");
    std::println("slow_reader: carol was disconnected after {} lines ({} KiB)", sent, sent * 901 / 1024);
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        std::println(stderr, "usage: test_chat CERTS_DIR   (create it with scripts/make-certs.sh)");
        return 2;
    }
    certs = argv[1];
    hub_rules();
    conversation();
    refused_clients();
    slow_reader();
    if (failures == 0) {
        std::println("test_chat: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
