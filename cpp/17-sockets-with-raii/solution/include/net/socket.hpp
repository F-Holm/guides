// RAII wrappers for POSIX TCP sockets.
//   Socket      owns a file descriptor (move-only); closes it in its destructor
//   TcpStream   a connected socket: send_all, read_line, shutdown, timeouts
//   TcpListener a listening socket: accept
// Every failure throws std::system_error with errno and a description.
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace net {

class Socket {
public:
    Socket() noexcept = default;
    explicit Socket(int fd) noexcept : fd_(fd) {}
    ~Socket() { reset(); }

    Socket(const Socket &) = delete;
    Socket &operator=(const Socket &) = delete;
    Socket(Socket &&other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    Socket &operator=(Socket &&other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.fd_, -1));
        }
        return *this;
    }

    int fd() const noexcept { return fd_; }
    explicit operator bool() const noexcept { return fd_ >= 0; }
    void reset(int fd = -1) noexcept;

private:
    int fd_ = -1;
};

// "host:port" of the local or remote end, for messages.
std::string local_address(const Socket &s);
std::string peer_address(const Socket &s);
std::uint16_t local_port(const Socket &s);

class TcpStream {
public:
    explicit TcpStream(Socket s) : sock_(std::move(s)) {}

    // Tries every address getaddrinfo returns for host (IPv6 and IPv4).
    static TcpStream connect(const std::string &host, std::uint16_t port);

    // Writes all of data, retrying after partial writes and EINTR. Never
    // raises SIGPIPE: a closed peer is reported as an EPIPE system_error.
    void send_all(std::string_view data);

    // Reads up to and including '\n'; returns the line without it (and
    // without a '\r' before it). std::nullopt on end of stream before any byte.
    // Throws if a line exceeds max_line bytes.
    std::optional<std::string> read_line(std::size_t max_line = 64 * 1024);

    void set_timeout(std::chrono::milliseconds t);  // receive and send timeouts
    void shutdown_write();                          // half-close: the peer reads EOF

    const Socket &socket() const { return sock_; }

private:
    Socket sock_;
    std::string buffer_;  // bytes received after the last returned line
};

class TcpListener {
public:
    // Binds to host:port ("" = any address, IPv6 and IPv4; port 0 = pick a free port).
    static TcpListener bind(const std::string &host, std::uint16_t port, int backlog = 64);

    TcpStream accept();
    std::uint16_t port() const { return local_port(sock_); }
    const Socket &socket() const { return sock_; }
    // Unblocks a thread waiting in accept(), which then throws.
    void shutdown();

private:
    explicit TcpListener(Socket s) : sock_(std::move(s)) {}
    Socket sock_;
};

} // namespace net
