#include "net/socket.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <memory>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <system_error>
#include <unistd.h>

namespace net {

namespace {

[[noreturn]] void throw_errno(const std::string &what) {
    throw std::system_error(errno, std::generic_category(), what);
}

// getaddrinfo's result list, freed by freeaddrinfo: a unique_ptr with a custom deleter.
using AddrInfo = std::unique_ptr<addrinfo, decltype(&freeaddrinfo)>;

AddrInfo resolve(const std::string &host, std::uint16_t port, bool passive) {
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;  // IPv4 or IPv6
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = passive ? AI_PASSIVE : 0;
    addrinfo *res = nullptr;
    const std::string service = std::to_string(port);
    const int rc = ::getaddrinfo(host.empty() ? nullptr : host.c_str(), service.c_str(), &hints, &res);
    if (rc != 0) {
        // getaddrinfo has its own error codes: no errno, so a plain runtime_error.
        throw std::runtime_error("resolve " + host + ": " + ::gai_strerror(rc));
    }
    return AddrInfo(res, &freeaddrinfo);
}

std::string format_address(const sockaddr_storage &ss) {
    char host[INET6_ADDRSTRLEN] = {};
    std::uint16_t port = 0;
    if (ss.ss_family == AF_INET) {
        const auto *in = reinterpret_cast<const sockaddr_in *>(&ss);
        ::inet_ntop(AF_INET, &in->sin_addr, host, sizeof host);
        port = ntohs(in->sin_port);
        return std::string(host) + ":" + std::to_string(port);
    }
    const auto *in6 = reinterpret_cast<const sockaddr_in6 *>(&ss);
    ::inet_ntop(AF_INET6, &in6->sin6_addr, host, sizeof host);
    port = ntohs(in6->sin6_port);
    return "[" + std::string(host) + "]:" + std::to_string(port);
}

// Disables Nagle's algorithm, which holds back a small write until the previous
// one is acknowledged. With small request/response lines, and a peer that
// delays its acknowledgements, that costs about 40 ms per exchange on Linux.
void set_no_delay(int fd) {
    const int one = 1;
    ::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
}

template <typename GetName>
sockaddr_storage name_of(const Socket &s, GetName get, const char *what) {
    sockaddr_storage ss{};
    socklen_t len = sizeof ss;
    if (get(s.fd(), reinterpret_cast<sockaddr *>(&ss), &len) != 0) {
        throw_errno(what);
    }
    return ss;
}

} // namespace

void Socket::reset(int fd) noexcept {
    if (fd_ >= 0) {
        ::close(fd_);  // errors are ignored: nothing useful can be done here
    }
    fd_ = fd;
}

std::string local_address(const Socket &s) { return format_address(name_of(s, ::getsockname, "getsockname")); }
std::string peer_address(const Socket &s) { return format_address(name_of(s, ::getpeername, "getpeername")); }

std::uint16_t local_port(const Socket &s) {
    const sockaddr_storage ss = name_of(s, ::getsockname, "getsockname");
    return ss.ss_family == AF_INET ? ntohs(reinterpret_cast<const sockaddr_in *>(&ss)->sin_port)
                                   : ntohs(reinterpret_cast<const sockaddr_in6 *>(&ss)->sin6_port);
}

TcpStream TcpStream::connect(const std::string &host, std::uint16_t port) {
    AddrInfo list = resolve(host, port, false);
    int last_errno = 0;
    for (const addrinfo *ai = list.get(); ai != nullptr; ai = ai->ai_next) {
        Socket s(::socket(ai->ai_family, ai->ai_socktype | SOCK_CLOEXEC, ai->ai_protocol));
        if (!s) {
            last_errno = errno;
            continue;
        }
        if (::connect(s.fd(), ai->ai_addr, ai->ai_addrlen) == 0) {
            set_no_delay(s.fd());
            return TcpStream(std::move(s));
        }
        last_errno = errno;  // `s` closes itself; try the next address
    }
    throw std::system_error(last_errno, std::generic_category(), "connect " + host + ":" + std::to_string(port));
}

void TcpStream::send_all(std::string_view data) {
    while (!data.empty()) {
        const ssize_t n = ::send(sock_.fd(), data.data(), data.size(), MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw_errno("send");
        }
        data.remove_prefix(static_cast<std::size_t>(n));  // a partial write: send the rest
    }
}

std::optional<std::string> TcpStream::read_line(std::size_t max_line) {
    while (true) {
        if (const auto nl = buffer_.find('\n'); nl != std::string::npos) {
            std::string line = buffer_.substr(0, nl);
            buffer_.erase(0, nl + 1);
            if (line.ends_with('\r')) {
                line.pop_back();
            }
            return line;
        }
        if (buffer_.size() > max_line) {
            throw std::system_error(std::make_error_code(std::errc::message_size), "read_line: line too long");
        }
        char chunk[4096];
        const ssize_t n = ::recv(sock_.fd(), chunk, sizeof chunk, 0);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            throw_errno("recv");  // EAGAIN/EWOULDBLOCK: the timeout expired
        }
        if (n == 0) {  // orderly shutdown by the peer
            if (buffer_.empty()) {
                return std::nullopt;
            }
            return std::exchange(buffer_, {});  // a last line without '\n'
        }
        buffer_.append(chunk, static_cast<std::size_t>(n));
    }
}

void TcpStream::set_timeout(std::chrono::milliseconds t) {
    timeval tv{};
    tv.tv_sec = static_cast<time_t>(t.count() / 1000);
    tv.tv_usec = static_cast<suseconds_t>((t.count() % 1000) * 1000);
    if (::setsockopt(sock_.fd(), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv) != 0 ||
        ::setsockopt(sock_.fd(), SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv) != 0) {
        throw_errno("setsockopt timeout");
    }
}

void TcpStream::shutdown_write() {
    if (::shutdown(sock_.fd(), SHUT_WR) != 0) {
        throw_errno("shutdown");
    }
}

TcpListener TcpListener::bind(const std::string &host, std::uint16_t port, int backlog) {
    AddrInfo list = resolve(host, port, true);
    // Prefer IPv6 for the wildcard address: with IPV6_V6ONLY off, one socket
    // accepts IPv4 clients too (as ::ffff:a.b.c.d).
    const addrinfo *chosen = list.get();
    for (const addrinfo *ai = list.get(); ai != nullptr; ai = ai->ai_next) {
        if (host.empty() && ai->ai_family == AF_INET6) {
            chosen = ai;
            break;
        }
    }
    Socket s(::socket(chosen->ai_family, chosen->ai_socktype | SOCK_CLOEXEC, chosen->ai_protocol));
    if (!s) {
        throw_errno("socket");
    }
    const int one = 1, zero = 0;
    // SO_REUSEADDR: restart a server at once, without waiting for TIME_WAIT connections to expire.
    ::setsockopt(s.fd(), SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    if (chosen->ai_family == AF_INET6) {
        ::setsockopt(s.fd(), IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof zero);
    }
    if (::bind(s.fd(), chosen->ai_addr, chosen->ai_addrlen) != 0) {
        throw_errno("bind " + (host.empty() ? std::string("*") : host) + ":" + std::to_string(port));
    }
    if (::listen(s.fd(), backlog) != 0) {
        throw_errno("listen");
    }
    return TcpListener(std::move(s));
}

TcpStream TcpListener::accept() {
    while (true) {
        const int fd = ::accept4(sock_.fd(), nullptr, nullptr, SOCK_CLOEXEC);
        if (fd >= 0) {
            set_no_delay(fd);
            return TcpStream(Socket(fd));
        }
        if (errno != EINTR && errno != ECONNABORTED) {
            throw_errno("accept");
        }
    }
}

void TcpListener::shutdown() { ::shutdown(sock_.fd(), SHUT_RDWR); }

} // namespace net
