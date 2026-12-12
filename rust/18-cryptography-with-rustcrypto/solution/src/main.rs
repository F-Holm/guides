//! The `seal` command. Passwords are read from the first line of standard
//! input: arguments are visible to every user in `ps`.
use std::fs::{self, File, OpenOptions};
use std::io::{self, BufWriter, IsTerminal, Write};
use std::os::unix::fs::OpenOptionsExt;
use std::process::ExitCode;

use seal::{Error, file, hash, hex, password, sign};
use zeroize::Zeroizing;

const USAGE: &str = "\
usage: seal sha256 FILE
       seal encrypt|decrypt IN OUT      (password on standard input)
       seal keygen NAME                 (writes NAME.key and NAME.pub)
       seal sign NAME.key FILE          (writes FILE.sig)
       seal verify NAME.pub FILE FILE.sig
       seal passwd                      (password on standard input)
       seal check HASH                  (password on standard input)";

fn read_password() -> Result<Zeroizing<String>, Error> {
    if io::stdin().is_terminal() {
        eprint!("password (will be shown): ");
    }
    let mut line = Zeroizing::new(String::new());
    io::stdin().read_line(&mut line)?;
    let len = line.trim_end_matches(['\r', '\n']).len();
    line.truncate(len);
    if line.is_empty() {
        return Err(Error::Password("the password is empty"));
    }
    Ok(line)
}

/// Creates a file that must not exist yet, with these permissions from the
/// start: creating it first and restricting it later leaves a window.
fn create_new(path: &str, mode: u32) -> Result<File, Error> {
    let file = OpenOptions::new()
        .write(true)
        .create_new(true)
        .mode(mode)
        .open(path);
    file.map_err(|e| Error::Io(io::Error::new(e.kind(), format!("{path}: {e}"))))
}

/// Writes to a temporary file, renamed to `path` only if `f` succeeds, so
/// that no partial or unauthenticated output is left behind.
fn write_atomically(
    path: &str,
    f: impl FnOnce(&mut BufWriter<File>) -> Result<(), Error>,
) -> Result<(), Error> {
    let temporary = format!("{path}.partial");
    let mut out = BufWriter::new(create_new(&temporary, 0o600)?);
    let result = f(&mut out)
        .and_then(|()| Ok(out.get_ref().sync_all()?))
        .and_then(|()| Ok(fs::rename(&temporary, path)?));
    if result.is_err() {
        let _ = fs::remove_file(&temporary);
    }
    result
}

fn run(args: &[&str]) -> Result<bool, Error> {
    match args {
        ["sha256", path] => println!("{}  {path}", hex(&hash::sha256(File::open(path)?)?)),
        ["encrypt", input, output] => {
            let input = File::open(input)?;
            let password = read_password()?;
            write_atomically(output, |out| {
                file::encrypt(input, out, password.as_bytes(), file::Cost::default())
            })?;
        }
        ["decrypt", input, output] => {
            let input = File::open(input)?;
            let password = read_password()?;
            write_atomically(output, |out| file::decrypt(input, out, password.as_bytes()))?;
        }
        ["keygen", name] => {
            let key = sign::generate()?;
            create_new(&format!("{name}.key"), 0o600)?
                .write_all(sign::private_to_pem(&key)?.as_bytes())?;
            create_new(&format!("{name}.pub"), 0o644)?
                .write_all(sign::public_to_pem(&key.verifying_key())?.as_bytes())?;
        }
        ["sign", key, path] => {
            let pem = Zeroizing::new(fs::read_to_string(key)?);
            let signature = sign::sign(&sign::private_from_pem(&pem)?, &fs::read(path)?);
            fs::write(format!("{path}.sig"), signature)?;
        }
        ["verify", key, path, signature] => {
            let key = sign::public_from_pem(&fs::read_to_string(key)?)?;
            sign::verify(&key, &fs::read(path)?, &fs::read(signature)?)?;
            println!("valid signature");
        }
        ["passwd"] => println!("{}", password::hash(read_password()?.as_bytes())?),
        ["check", stored] => {
            if !password::verify(read_password()?.as_bytes(), stored)? {
                return Err(Error::Password("wrong password"));
            }
            println!("correct password");
        }
        _ => return Ok(false),
    }
    Ok(true)
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let args: Vec<&str> = args.iter().map(String::as_str).collect();
    match run(&args) {
        Ok(true) => ExitCode::SUCCESS,
        Ok(false) => {
            eprintln!("{USAGE}");
            ExitCode::from(2)
        }
        Err(e) => {
            eprintln!("seal: {e}");
            ExitCode::FAILURE
        }
    }
}
