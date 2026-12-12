//! `cargo run --example certs -- DIR USER...`: certificates to try the chat.
use std::path::Path;

#[path = "../tests/common/pki.rs"]
mod pki;

fn main() -> std::io::Result<()> {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [dir, users @ ..] = args.as_slice() else {
        eprintln!("usage: certs DIR USER...");
        std::process::exit(2);
    };
    let users: Vec<&str> = users.iter().map(String::as_str).collect();
    pki::create(Path::new(dir), &users)?;
    println!("certificates for {} in {dir}", users.join(", "));
    Ok(())
}
