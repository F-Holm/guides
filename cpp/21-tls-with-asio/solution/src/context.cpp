#include "tls/tls.hpp"

#include <memory>
#include <openssl/ssl.h>
#include <openssl/x509.h>

namespace tls {

asio::ssl::context make_server_context(const ServerConfig &config) {
    asio::ssl::context ctx(asio::ssl::context::tls_server);
    // Asio has no option for "TLS 1.3 only": native_handle() gives the SSL_CTX*
    // for anything OpenSSL can do and Asio does not wrap.
    SSL_CTX_set_min_proto_version(ctx.native_handle(), TLS1_3_VERSION);
    ctx.use_certificate_chain_file(config.certificate.string());  // throws asio::system_error
    ctx.use_private_key_file(config.private_key.string(), asio::ssl::context::pem);
    if (SSL_CTX_check_private_key(ctx.native_handle()) != 1) {
        throw std::runtime_error("the private key does not match the certificate");
    }
    if (config.client_ca) {
        ctx.load_verify_file(config.client_ca->string());
        ctx.set_verify_mode(asio::ssl::verify_peer | asio::ssl::verify_fail_if_no_peer_cert);
    }
    return ctx;
}

asio::ssl::context make_client_context(const ClientConfig &config) {
    asio::ssl::context ctx(asio::ssl::context::tls_client);
    SSL_CTX_set_min_proto_version(ctx.native_handle(), config.min_version);
    SSL_CTX_set_max_proto_version(ctx.native_handle(), config.max_version);
    if (config.ca) {
        ctx.load_verify_file(config.ca->string());
    } else {
        ctx.set_default_verify_paths();  // the system's store, e.g. /etc/ssl/certs
    }
    if (config.certificate && config.private_key) {
        ctx.use_certificate_chain_file(config.certificate->string());
        ctx.use_private_key_file(config.private_key->string(), asio::ssl::context::pem);
    }
    ctx.set_verify_mode(config.verify ? asio::ssl::verify_peer : asio::ssl::verify_none);
    return ctx;
}

std::string describe(SSL *ssl) { return std::string(SSL_get_version(ssl)) + " " + SSL_get_cipher_name(ssl); }

std::string peer_subject(SSL *ssl) {
    // SSL_get1_peer_certificate returns a new reference: free it.
    const std::unique_ptr<X509, decltype(&X509_free)> cert(SSL_get1_peer_certificate(ssl), &X509_free);
    if (!cert) {
        return {};
    }
    char buf[256];
    X509_NAME_oneline(X509_get_subject_name(cert.get()), buf, sizeof buf);  // "/CN=alice"
    std::string s = buf;
    return s.starts_with('/') ? s.substr(1) : s;
}

} // namespace tls
