// TLS configuration for the chat (from exercise 21): the server requires
// client certificates, and a user's name is the certificate's common name.
#pragma once

#include <asio/ip/tcp.hpp>
#include <asio/ssl/context.hpp>
#include <asio/ssl/stream.hpp>
#include <filesystem>
#include <string>

namespace chat {

namespace fs = std::filesystem;

asio::ssl::context server_context(const fs::path &cert, const fs::path &key, const fs::path &client_ca);
asio::ssl::context client_context(const fs::path &ca, const fs::path &cert, const fs::path &key);

// Before the handshake: SNI, and "the server's certificate must be valid for host".
void expect_host(asio::ssl::stream<asio::ip::tcp::socket> &stream, const std::string &host);

// The peer certificate's common name ("alice"), or "" if there is none.
std::string common_name(SSL *ssl);

} // namespace chat
