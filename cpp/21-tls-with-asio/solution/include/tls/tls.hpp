// TLS on Asio: contexts for servers and clients, an echo server (coroutines),
// and a blocking client that explains why verification failed.
#pragma once

#include <asio/any_io_executor.hpp>
#include <asio/awaitable.hpp>
#include <asio/io_context.hpp>
#include <asio/ip/tcp.hpp>
#include <asio/ssl/context.hpp>
#include <asio/ssl/stream.hpp>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>

namespace tls {

namespace fs = std::filesystem;

// ---- Contexts -------------------------------------------------------------------
struct ServerConfig {
    fs::path certificate;  // the chain: the server's certificate first, then intermediates
    fs::path private_key;
    std::optional<fs::path> client_ca;  // set: require a client certificate signed by this CA (mTLS)
};
asio::ssl::context make_server_context(const ServerConfig &config);

struct ClientConfig {
    std::optional<fs::path> ca;  // trust this CA; unset: the system's trusted CAs
    std::optional<fs::path> certificate, private_key;  // for mTLS
    bool verify = true;  // false: accept any certificate (-k): for debugging only
    int min_version = 0x0303;  // TLS 1.2 (TLS1_2_VERSION); TLS1_3_VERSION is 0x0304
    int max_version = 0;       // 0: the highest the library supports
};
asio::ssl::context make_client_context(const ClientConfig &config);

// "TLSv1.3 TLS_AES_256_GCM_SHA384"
std::string describe(SSL *ssl);
// The peer certificate's subject ("CN=alice"), or "" if it sent none.
std::string peer_subject(SSL *ssl);

// ---- The echo server ------------------------------------------------------------
struct Options {
    std::chrono::milliseconds handshake_timeout{std::chrono::seconds(10)};
    std::chrono::milliseconds idle{std::chrono::seconds(60)};
    bool log = true;
};
struct Stats {
    std::atomic<unsigned long> handshakes = 0;
    std::atomic<unsigned long> failed_handshakes = 0;
    std::atomic<unsigned long> lines = 0;
};

asio::ip::tcp::acceptor make_acceptor(const asio::any_io_executor &ex, const std::string &host, std::uint16_t port);
asio::awaitable<void> session(asio::ip::tcp::socket socket, asio::ssl::context &ctx, const Options &options, Stats &stats);
asio::awaitable<void> accept_loop(asio::ip::tcp::acceptor &acceptor, asio::ssl::context &ctx, const Options &options,
                                  Stats &stats);

// ---- A blocking client ----------------------------------------------------------
class VerifyError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class Client {
public:
    // Connects, sets SNI, and completes the handshake, verifying the server's
    // certificate chain and that it is valid for `host`. Throws VerifyError
    // (with the reason) or asio::system_error.
    Client(const std::string &host, std::uint16_t port, const ClientConfig &config);

    std::string describe() { return tls::describe(stream_.native_handle()); }
    std::string server_subject() { return peer_subject(stream_.native_handle()); }
    void send_line(const std::string &line);
    std::optional<std::string> read_line();  // std::nullopt: the server closed the connection
    void close();  // sends close_notify

private:
    asio::io_context io_;
    asio::ssl::context ctx_;
    asio::ssl::stream<asio::ip::tcp::socket> stream_;
    std::string buffer_;
    std::string verify_failure_;
};

} // namespace tls
