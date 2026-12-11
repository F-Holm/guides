#include "chat/tls.hpp"

#include <memory>
#include <openssl/ssl.h>
#include <openssl/x509v3.h>
#include <stdexcept>

namespace chat {

asio::ssl::context server_context(const fs::path &cert, const fs::path &key, const fs::path &client_ca) {
    asio::ssl::context ctx(asio::ssl::context::tls_server);
    SSL_CTX_set_min_proto_version(ctx.native_handle(), TLS1_3_VERSION);
    ctx.use_certificate_chain_file(cert.string());
    ctx.use_private_key_file(key.string(), asio::ssl::context::pem);
    ctx.load_verify_file(client_ca.string());
    ctx.set_verify_mode(asio::ssl::verify_peer | asio::ssl::verify_fail_if_no_peer_cert);
    return ctx;
}

asio::ssl::context client_context(const fs::path &ca, const fs::path &cert, const fs::path &key) {
    asio::ssl::context ctx(asio::ssl::context::tls_client);
    SSL_CTX_set_min_proto_version(ctx.native_handle(), TLS1_3_VERSION);
    ctx.load_verify_file(ca.string());
    ctx.use_certificate_chain_file(cert.string());
    ctx.use_private_key_file(key.string(), asio::ssl::context::pem);
    ctx.set_verify_mode(asio::ssl::verify_peer);
    return ctx;
}

void expect_host(asio::ssl::stream<asio::ip::tcp::socket> &stream, const std::string &host) {
    asio::error_code not_ip;
    asio::ip::make_address(host, not_ip);
    X509_VERIFY_PARAM *param = SSL_get0_param(stream.native_handle());
    const bool ok = not_ip ? SSL_set_tlsext_host_name(stream.native_handle(), host.c_str()) == 1 &&
                                 X509_VERIFY_PARAM_set1_host(param, host.c_str(), host.size()) == 1
                           : X509_VERIFY_PARAM_set1_ip_asc(param, host.c_str()) == 1;
    if (!ok) {
        throw std::runtime_error("cannot set the expected host " + host);
    }
}

std::string common_name(SSL *ssl) {
    const std::unique_ptr<X509, decltype(&X509_free)> cert(SSL_get1_peer_certificate(ssl), &X509_free);
    if (!cert) {
        return {};
    }
    char cn[256] = {};
    const int n = X509_NAME_get_text_by_NID(X509_get_subject_name(cert.get()), NID_commonName, cn, sizeof cn);
    return n > 0 ? std::string(cn, static_cast<std::size_t>(n)) : std::string();
}

} // namespace chat
