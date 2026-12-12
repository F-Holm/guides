//! Certificates for tests, and for `examples/certs.rs`.

use std::fs::{self, OpenOptions};
use std::io::{self, Write};
use std::os::unix::fs::OpenOptionsExt;
use std::path::Path;

use rcgen::{
    BasicConstraints, CertificateParams, DnType, ExtendedKeyUsagePurpose, IsCa, Issuer, KeyPair,
    KeyUsagePurpose,
};
use time::{Duration, OffsetDateTime};

fn write(dir: &Path, name: &str, cert: &str, key: &KeyPair) -> io::Result<()> {
    let options = |mode| {
        OpenOptions::new()
            .write(true)
            .create(true)
            .truncate(true)
            .mode(mode)
            .clone()
    };
    options(0o600)
        .open(dir.join(format!("{name}.key")))?
        .write_all(key.serialize_pem().as_bytes())?;
    options(0o644)
        .open(dir.join(format!("{name}.pem")))?
        .write_all(cert.as_bytes())
}

fn params(common_name: &str, days: i64) -> CertificateParams {
    let mut p = CertificateParams::default();
    p.distinguished_name.push(DnType::CommonName, common_name);
    p.not_before = OffsetDateTime::now_utc() - Duration::days(1);
    p.not_after = OffsetDateTime::now_utc() + Duration::days(days);
    p
}

type Ca = Issuer<'static, KeyPair>;

fn new_ca(dir: &Path, name: &str, common_name: &str) -> io::Result<Ca> {
    let mut p = params(common_name, 3650);
    p.is_ca = IsCa::Ca(BasicConstraints::Constrained(0));
    p.key_usages = vec![KeyUsagePurpose::KeyCertSign, KeyUsagePurpose::CrlSign];
    let key = KeyPair::generate().map_err(io::Error::other)?;
    write(
        dir,
        name,
        &p.self_signed(&key).map_err(io::Error::other)?.pem(),
        &key,
    )?;
    Ok(Issuer::new(p, key))
}

fn load_ca(dir: &Path, name: &str) -> io::Result<Ca> {
    let read = |extension: &str| fs::read_to_string(dir.join(format!("{name}.{extension}")));
    let key = KeyPair::from_pem(&read("key")?).map_err(io::Error::other)?;
    Issuer::from_ca_cert_pem(&read("pem")?, key).map_err(io::Error::other)
}

fn leaf(dir: &Path, file: &str, ca: &Ca, common_name: &str, names: &[&str]) -> io::Result<()> {
    let mut p = params(common_name, 90);
    let names: Vec<String> = names.iter().map(|n| n.to_string()).collect();
    p.extended_key_usages = vec![if names.is_empty() {
        ExtendedKeyUsagePurpose::ClientAuth
    } else {
        ExtendedKeyUsagePurpose::ServerAuth
    }];
    p.subject_alt_names = CertificateParams::new(names)
        .map_err(io::Error::other)?
        .subject_alt_names;
    p.key_usages = vec![KeyUsagePurpose::DigitalSignature];
    let key = KeyPair::generate().map_err(io::Error::other)?;
    write(
        dir,
        file,
        &p.signed_by(&key, ca).map_err(io::Error::other)?.pem(),
        &key,
    )
}

/// Creates in `dir`: a CA, a server certificate for localhost, one for each
/// user, and one for `mallory`, signed by another CA. If `dir` already has
/// a CA, only adds the users.
pub fn create(dir: &Path, users: &[&str]) -> io::Result<()> {
    fs::create_dir_all(dir)?;
    let ca = if dir.join("ca.key").exists() {
        load_ca(dir, "ca")?
    } else {
        let ca = new_ca(dir, "ca", "Chat CA")?;
        leaf(
            dir,
            "server",
            &ca,
            "localhost",
            &["localhost", "127.0.0.1", "::1"],
        )?;
        let other = new_ca(dir, "other-ca", "Untrusted CA")?;
        leaf(dir, "mallory", &other, "mallory", &[])?;
        ca
    };
    users
        .iter()
        .try_for_each(|user| leaf(dir, user, &ca, user, &[]))
}
