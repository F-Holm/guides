#include "tls/tls.hpp"

#include <asio/connect.hpp>
#include <asio/read_until.hpp>
#include <asio/write.hpp>
#include <openssl/ssl.h>
#include <openssl/x509.h>

namespace tls {

using asio::ip::tcp;

Client::Client(const std::string &host, std::uint16_t port, const ClientConfig &config)
    : ctx_(make_client_context(config)), stream_(io_, ctx_) {
    // SNI: tell the server which name we want, before it picks a certificate.
    // Only for names: RFC 6066 forbids IP addresses in SNI.
    asio::error_code not_ip;
    asio::ip::make_address(host, not_ip);
    if (not_ip && SSL_set_tlsext_host_name(stream_.native_handle(), host.c_str()) != 1) {
        throw std::runtime_error("SSL_set_tlsext_host_name failed");
    }
    if (config.verify) {
        // Ask OpenSSL itself to check that the certificate is valid for `host`,
        // as part of verifying the chain: then a mismatch has a proper error code
        // ("hostname mismatch"), and the server receives a meaningful alert.
        // (asio::ssl::host_name_verification checks the name in the callback
        // instead; a rejection there sends the server "internal error".)
        X509_VERIFY_PARAM *param = SSL_get0_param(stream_.native_handle());
        const int rc = not_ip ? X509_VERIFY_PARAM_set1_host(param, host.c_str(), host.size())
                              : X509_VERIFY_PARAM_set1_ip_asc(param, host.c_str());
        if (rc != 1) {
            throw std::runtime_error("cannot set the expected host name");
        }
        // OpenSSL calls this once per certificate in the chain, from the root (the
        // highest depth) down to the server's own (depth 0), with its verdict.
        // Returning it unchanged keeps OpenSSL's decision; we only record why.
        stream_.set_verify_callback([this](bool preverified, asio::ssl::verify_context &vc) {
            if (!preverified && verify_failure_.empty()) {
                X509_STORE_CTX *sc = vc.native_handle();
                verify_failure_ = std::string(X509_verify_cert_error_string(X509_STORE_CTX_get_error(sc))) +
                                  " (depth " + std::to_string(X509_STORE_CTX_get_error_depth(sc)) + ")";
            }
            return preverified;
        });
    }
    tcp::resolver resolver(io_);
    asio::connect(stream_.lowest_layer(), resolver.resolve(host, std::to_string(port)));
    stream_.lowest_layer().set_option(tcp::no_delay(true));
    asio::error_code ec;
    stream_.handshake(asio::ssl::stream_base::client, ec);
    if (ec) {
        if (!verify_failure_.empty()) {
            throw VerifyError("certificate verification failed: " + verify_failure_);
        }
        throw asio::system_error(ec, "handshake");
    }
}

void Client::send_line(const std::string &line) { asio::write(stream_, asio::buffer(line + "\n")); }

std::optional<std::string> Client::read_line() {
    asio::error_code ec;
    const std::size_t n = asio::read_until(stream_, asio::dynamic_buffer(buffer_), '\n', ec);
    if (ec == asio::error::eof) {
        return std::nullopt;
    }
    if (ec) {
        throw asio::system_error(ec, "read");  // includes the server's alerts, such as "certificate required"
    }
    std::string line = buffer_.substr(0, n - 1);
    buffer_.erase(0, n);
    return line;
}

void Client::close() {
    asio::error_code ec;
    stream_.shutdown(ec);  // sends close_notify, waits for the server's (errors ignored: we are leaving)
    stream_.lowest_layer().close(ec);
}

} // namespace tls
