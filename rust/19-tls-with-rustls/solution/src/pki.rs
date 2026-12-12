//! A small certificate authority, for development and tests.

use std::fs::{self, OpenOptions};
use std::io::{self, Write};
use std::os::unix::fs::OpenOptionsExt;
use std::path::Path;

use rcgen::{
    BasicConstraints, CertificateParams, DnType, ExtendedKeyUsagePurpose, IsCa, Issuer, KeyPair,
    KeyUsagePurpose,
};
use time::{Duration, OffsetDateTime};

/// A certificate and its private key, as PEM text.
pub struct Pair {
    pub cert: String,
    pub key: String,
}

impl Pair {
    /// Writes `DIR/NAME.pem` and `DIR/NAME.key` (mode 0600).
    pub fn save(&self, dir: &Path, name: &str) -> io::Result<()> {
        let create = |extension: &str, mode: u32| {
            let path = dir.join(format!("{name}.{extension}"));
            OpenOptions::new()
                .write(true)
                .create_new(true)
                .mode(mode)
                .open(&path)
                .map_err(|e| with_path(&path, e))
        };
        create("key", 0o600)?.write_all(self.key.as_bytes())?;
        create("pem", 0o644)?.write_all(self.cert.as_bytes())
    }

    pub fn load(dir: &Path, name: &str) -> io::Result<Pair> {
        let read = |extension: &str| {
            let path = dir.join(format!("{name}.{extension}"));
            fs::read_to_string(&path).map_err(|e| with_path(&path, e))
        };
        Ok(Pair {
            cert: read("pem")?,
            key: read("key")?,
        })
    }
}

fn with_path(path: &Path, e: io::Error) -> io::Error {
    io::Error::new(e.kind(), format!("{}: {e}", path.display()))
}

/// When a certificate is valid, in days from now.
#[derive(Debug, Clone, Copy)]
pub struct Validity {
    pub from: i64,
    pub to: i64,
}

impl Default for Validity {
    /// Starts a day ago, to tolerate clocks that disagree a little.
    fn default() -> Validity {
        Validity { from: -1, to: 90 }
    }
}

pub struct Ca {
    issuer: Issuer<'static, KeyPair>,
    pair: Pair,
}

fn params(name: &str, validity: Validity) -> Result<CertificateParams, rcgen::Error> {
    let mut p = CertificateParams::new(Vec::new())?;
    p.distinguished_name.push(DnType::CommonName, name);
    let now = OffsetDateTime::now_utc();
    p.not_before = now + Duration::days(validity.from);
    p.not_after = now + Duration::days(validity.to);
    Ok(p)
}

impl Ca {
    pub fn new(name: &str) -> Result<Ca, rcgen::Error> {
        let mut p = params(name, Validity { from: -1, to: 3650 })?;
        // It may sign certificates, but not other CAs.
        p.is_ca = IsCa::Ca(BasicConstraints::Constrained(0));
        p.key_usages = vec![KeyUsagePurpose::KeyCertSign, KeyUsagePurpose::CrlSign];
        let key = KeyPair::generate()?; // ECDSA, the default
        let pair = Pair {
            cert: p.self_signed(&key)?.pem(),
            key: key.serialize_pem(),
        };
        Ok(Ca {
            issuer: Issuer::new(p, key),
            pair,
        })
    }

    pub fn from_pair(pair: Pair) -> Result<Ca, rcgen::Error> {
        let issuer = Issuer::from_ca_cert_pem(&pair.cert, KeyPair::from_pem(&pair.key)?)?;
        Ok(Ca { issuer, pair })
    }

    /// The certificate that the other side must trust, and the key that
    /// nobody else may see.
    pub fn pair(&self) -> &Pair {
        &self.pair
    }

    fn issue(
        &self,
        mut p: CertificateParams,
        usage: ExtendedKeyUsagePurpose,
    ) -> Result<Pair, rcgen::Error> {
        p.is_ca = IsCa::ExplicitNoCa;
        p.key_usages = vec![KeyUsagePurpose::DigitalSignature];
        p.extended_key_usages = vec![usage];
        p.use_authority_key_identifier_extension = true;
        let key = KeyPair::generate()?;
        Ok(Pair {
            cert: p.signed_by(&key, &self.issuer)?.pem(),
            key: key.serialize_pem(),
        })
    }

    /// `names` are the DNS names and IP addresses that clients may use to
    /// connect: the subject alternative names. The common name is not used
    /// to verify a server.
    pub fn issue_server(&self, names: &[&str], validity: Validity) -> Result<Pair, rcgen::Error> {
        let mut p = params(names.first().copied().unwrap_or("server"), validity)?;
        // IP addresses are recognized, and become IP entries.
        p.subject_alt_names =
            CertificateParams::new(names.iter().map(|n| n.to_string()).collect::<Vec<_>>())?
                .subject_alt_names;
        self.issue(p, ExtendedKeyUsagePurpose::ServerAuth)
    }

    /// The common name is the client's identity for our server.
    pub fn issue_client(&self, name: &str, validity: Validity) -> Result<Pair, rcgen::Error> {
        self.issue(params(name, validity)?, ExtendedKeyUsagePurpose::ClientAuth)
    }
}
