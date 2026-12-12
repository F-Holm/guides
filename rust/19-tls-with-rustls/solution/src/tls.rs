//! rustls configurations, from PEM text.

use std::sync::Arc;

use tokio_rustls::rustls::crypto::{CryptoProvider, aws_lc_rs};
use tokio_rustls::rustls::pki_types::pem::PemObject;
use tokio_rustls::rustls::pki_types::{CertificateDer, PrivateKeyDer};
use tokio_rustls::rustls::server::WebPkiClientVerifier;
use tokio_rustls::rustls::{ClientConfig, RootCertStore, ServerConfig};
use x509_parser::prelude::{FromDer, X509Certificate};

use crate::pki::Pair;

/// Any problem while building a configuration: all of them are fatal at
/// startup, and only their message matters.
pub type Error = Box<dyn std::error::Error + Send + Sync>;

/// Application protocol (ALPN). Both sides must agree, so a client of
/// another protocol that connects by mistake fails in the handshake.
pub const ALPN: &[u8] = b"notes/1";

/// The cryptography that rustls uses. Being explicit avoids depending on a
/// process-wide default, which is ambiguous if two providers are compiled in.
pub fn provider() -> Arc<CryptoProvider> {
    Arc::new(aws_lc_rs::default_provider())
}

/// What the server asks of its clients.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum ClientAuth {
    /// No certificate, no connection.
    Required,
    /// Clients without a certificate are anonymous. One that is presented
    /// must still be valid.
    Optional,
}

/// Every certificate in the text: the leaf first, then any intermediates.
fn chain(pem: &str) -> Result<Vec<CertificateDer<'static>>, Error> {
    let certs = CertificateDer::pem_slice_iter(pem.as_bytes()).collect::<Result<Vec<_>, _>>()?;
    if certs.is_empty() {
        Err("no certificate in the PEM text".into())
    } else {
        Ok(certs)
    }
}

fn roots(ca_pem: &str) -> Result<RootCertStore, Error> {
    let mut store = RootCertStore::empty();
    for cert in chain(ca_pem)? {
        store.add(cert)?;
    }
    Ok(store)
}

fn key(pair: &Pair) -> Result<PrivateKeyDer<'static>, Error> {
    Ok(PrivateKeyDer::from_pem_slice(pair.key.as_bytes())?)
}

pub fn server_config(
    identity: &Pair,
    client_ca: &str,
    auth: ClientAuth,
) -> Result<Arc<ServerConfig>, Error> {
    let verifier =
        WebPkiClientVerifier::builder_with_provider(Arc::new(roots(client_ca)?), provider());
    let verifier = match auth {
        ClientAuth::Required => verifier.build()?,
        ClientAuth::Optional => verifier.allow_unauthenticated().build()?,
    };
    let mut config = ServerConfig::builder_with_provider(provider())
        .with_safe_default_protocol_versions()? // TLS 1.2 and 1.3
        .with_client_cert_verifier(verifier)
        // Fails here if the key does not match the certificate.
        .with_single_cert(chain(&identity.cert)?, key(identity)?)?;
    config.alpn_protocols = vec![ALPN.to_vec()];
    Ok(Arc::new(config))
}

/// Trusts only `server_ca`, not the public authorities.
pub fn client_config(server_ca: &str, identity: Option<&Pair>) -> Result<Arc<ClientConfig>, Error> {
    let builder = ClientConfig::builder_with_provider(provider())
        .with_safe_default_protocol_versions()?
        .with_root_certificates(roots(server_ca)?);
    let mut config = match identity {
        Some(pair) => builder.with_client_auth_cert(chain(&pair.cert)?, key(pair)?)?,
        None => builder.with_no_client_auth(),
    };
    config.alpn_protocols = vec![ALPN.to_vec()];
    Ok(Arc::new(config))
}

/// The subject's common name. Only meaningful for a certificate that the
/// handshake has already verified.
pub fn common_name(cert: &CertificateDer<'_>) -> Option<String> {
    let (_, cert) = X509Certificate::from_der(cert).ok()?;
    let name = cert.subject().iter_common_name().next()?.as_str().ok()?;
    Some(name.to_string())
}
