//! `tlsinfo HOST[:PORT]`: connects to a public server, verifies it against
//! the authorities that browsers trust, and describes the session.
use std::process::ExitCode;
use std::sync::Arc;

use notes_tls::tls::{Error, provider};
use tokio::net::TcpStream;
use tokio_rustls::TlsConnector;
use tokio_rustls::rustls::pki_types::ServerName;
use tokio_rustls::rustls::{ClientConfig, RootCertStore};
use x509_parser::prelude::{FromDer, X509Certificate};

async fn run(target: &str) -> Result<(), Error> {
    let (host, port) = match target.rsplit_once(':') {
        Some((host, port)) => (host, port.parse()?),
        None => (target, 443u16),
    };
    // Mozilla's list, compiled into the program.
    let roots = RootCertStore {
        roots: webpki_roots::TLS_SERVER_ROOTS.to_vec(),
    };
    let mut config = ClientConfig::builder_with_provider(provider())
        .with_safe_default_protocol_versions()?
        .with_root_certificates(roots)
        .with_no_client_auth();
    config.alpn_protocols = vec![b"h2".to_vec(), b"http/1.1".to_vec()];
    let tcp = TcpStream::connect((host, port)).await?;
    let tls = TlsConnector::from(Arc::new(config))
        .connect(ServerName::try_from(host.to_string())?, tcp)
        .await?;
    let session = tls.get_ref().1;
    println!(
        "version  {:?}",
        session.protocol_version().ok_or("no version")?
    );
    println!(
        "cipher   {:?}",
        session
            .negotiated_cipher_suite()
            .ok_or("no cipher suite")?
            .suite()
    );
    println!(
        "group    {:?}",
        session
            .negotiated_key_exchange_group()
            .ok_or("no group")?
            .name()
    );
    println!(
        "alpn     {}",
        String::from_utf8_lossy(session.alpn_protocol().unwrap_or(b"-"))
    );
    for (i, der) in session
        .peer_certificates()
        .unwrap_or_default()
        .iter()
        .enumerate()
    {
        let (_, cert) = X509Certificate::from_der(der)?;
        println!("cert {i}   {}", cert.subject());
        println!("         issued by {}", cert.issuer());
        println!("         valid until {}", cert.validity().not_after);
        if let Some(names) = cert.subject_alternative_name()? {
            let names: Vec<String> = names
                .value
                .general_names
                .iter()
                .map(|n| n.to_string())
                .collect();
            println!("         {}", names.join(", "));
        }
    }
    Ok(())
}

#[tokio::main]
async fn main() -> ExitCode {
    let Some(target) = std::env::args().nth(1) else {
        eprintln!("usage: tlsinfo HOST[:PORT]");
        return ExitCode::from(2);
    };
    match run(&target).await {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("tlsinfo: {target}: {e}");
            ExitCode::FAILURE
        }
    }
}
