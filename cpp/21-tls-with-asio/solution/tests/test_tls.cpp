// Runs a TLS echo server in-process with each test certificate, and checks
// what a verifying client accepts and refuses.  Usage: test_tls CERTS_DIR
#include <asio/co_spawn.hpp>
#include <asio/io_context.hpp>
#include <asio/post.hpp>
#include <asio/strand.hpp>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <optional>
#include <print>
#include <string>
#include <thread>

#include <openssl/ssl.h>

#include "tls/tls.hpp"

namespace fs = std::filesystem;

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

class TestServer {
public:
    explicit TestServer(const std::string &name, bool require_client_cert = false)
        : ctx_(tls::make_server_context({certs / (name + ".pem"), certs / (name + ".key"),
                                         require_client_cert ? std::optional(certs / "ca.pem") : std::nullopt})) {
        options_.log = false;
        auto control = asio::make_strand(io_);
        acceptor_.emplace(tls::make_acceptor(control, "127.0.0.1", 0));
        asio::co_spawn(control, tls::accept_loop(*acceptor_, ctx_, options_, stats_),
                       [](std::exception_ptr e) { if (e) std::rethrow_exception(e); });
        thread_ = std::jthread([this] { io_.run(); });
    }
    ~TestServer() {
        asio::post(acceptor_->get_executor(), [this] { acceptor_->close(); });
        io_.stop();
    }
    TestServer(const TestServer &) = delete;
    TestServer &operator=(const TestServer &) = delete;
    std::uint16_t port() const { return acceptor_->local_endpoint().port(); }
    tls::Stats &stats() { return stats_; }

private:
    asio::ssl::context ctx_;
    tls::Options options_;
    tls::Stats stats_;
    asio::io_context io_;
    std::optional<asio::ip::tcp::acceptor> acceptor_;
    std::jthread thread_;  // declared last: joined first
};

tls::ClientConfig trusting_ca() {
    tls::ClientConfig c;
    c.ca = certs / "ca.pem";
    return c;
}

// The reason a client gives up, or "" if it connects and echoes.
std::string attempt(std::uint16_t port, const tls::ClientConfig &config, const std::string &host = "localhost") {
    try {
        tls::Client client(host, port, config);
        client.send_line("ping");
        const auto reply = client.read_line();
        client.close();
        return reply == "ping" ? "" : "bad reply";
    } catch (const std::exception &e) {
        return e.what();
    }
}

void verified_connection() {
    TestServer server("server");
    tls::Client client("localhost", server.port(), trusting_ca());
    CHECK(client.describe().starts_with("TLSv1.3 "));
    CHECK(client.server_subject() == "CN=localhost");
    client.send_line("hello");
    client.send_line("world");
    CHECK(client.read_line() == "hello");
    CHECK(client.read_line() == "world");
    client.close();
    CHECK(attempt(server.port(), trusting_ca(), "127.0.0.1").empty());  // the IP address SAN
    CHECK(server.stats().handshakes == 2 && server.stats().lines == 3);
}

void refused_certificates() {
    {
        TestServer server("server");
        tls::ClientConfig system_store;  // no -C: the system's CAs do not know our test CA
        CHECK(attempt(server.port(), system_store).starts_with("certificate verification failed: unable to get local issuer certificate"));
    }
    {
        TestServer server("other");
        CHECK(attempt(server.port(), trusting_ca()) ==
              "certificate verification failed: unable to get local issuer certificate (depth 0)");
        CHECK(server.stats().failed_handshakes == 1);
        tls::ClientConfig insecure = trusting_ca();
        insecure.verify = false;
        CHECK(attempt(server.port(), insecure).empty());  // -k accepts anything: that is the danger
    }
    {
        TestServer server("wronghost");
        CHECK(attempt(server.port(), trusting_ca()) == "certificate verification failed: hostname mismatch (depth 0)");
        CHECK(attempt(server.port(), trusting_ca(), "127.0.0.1") ==
              "certificate verification failed: IP address mismatch (depth 0)");
    }
    {
        TestServer server("expired");
        CHECK(attempt(server.port(), trusting_ca()) == "certificate verification failed: certificate has expired (depth 0)");
    }
}

void client_certificates() {
    TestServer server("server", true);
    // TLS 1.3: the client finishes its handshake before the server checks the
    // client's certificate, so the refusal arrives as an alert on the first read.
    CHECK(attempt(server.port(), trusting_ca()).starts_with("read: tlsv13 alert certificate required"));
    tls::ClientConfig alice = trusting_ca();
    alice.certificate = certs / "client.pem";
    alice.private_key = certs / "client.key";
    {
        tls::Client client("localhost", server.port(), alice);
        client.send_line("from alice");
        CHECK(client.read_line() == "from alice");
        client.close();
    }
    tls::ClientConfig mallory = trusting_ca();
    mallory.certificate = certs / "other.pem";
    mallory.private_key = certs / "other.key";
    CHECK(attempt(server.port(), mallory).starts_with("read: tlsv1 alert unknown ca"));
    CHECK(server.stats().handshakes == 1 && server.stats().failed_handshakes == 2);
}

void protocol_versions() {
    TestServer server("server");
    tls::ClientConfig old = trusting_ca();
    old.max_version = TLS1_2_VERSION;
    CHECK(attempt(server.port(), old).starts_with("handshake: tlsv1 alert protocol version"));
}

void configuration_errors() {
    bool mismatch = false;
    try {
        tls::make_server_context({certs / "server.pem", certs / "client.key", std::nullopt});
    } catch (const std::exception &e) {
        mismatch = std::string(e.what()).find("key values mismatch") != std::string::npos ||
                   std::string(e.what()) == "the private key does not match the certificate";
    }
    CHECK(mismatch);
    bool missing = false;
    try {
        tls::make_server_context({certs / "nope.pem", certs / "server.key", std::nullopt});
    } catch (const std::exception &) {
        missing = true;
    }
    CHECK(missing);
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 2) {
        std::println(stderr, "usage: test_tls CERTS_DIR   (create it with scripts/make-certs.sh)");
        return 2;
    }
    certs = argv[1];
    verified_connection();
    refused_certificates();
    client_certificates();
    protocol_versions();
    configuration_errors();
    if (failures == 0) {
        std::println("test_tls: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
