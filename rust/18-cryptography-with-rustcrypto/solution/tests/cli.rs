//! The binary, with OpenSSL as a second opinion.
use std::fs;
use std::io::Write;
use std::os::unix::fs::PermissionsExt;
use std::path::PathBuf;
use std::process::{Command, Stdio};

/// A directory for one test, emptied at the start.
fn workdir(name: &str) -> PathBuf {
    let dir = PathBuf::from(env!("CARGO_TARGET_TMPDIR")).join(name);
    let _ = fs::remove_dir_all(&dir);
    fs::create_dir_all(&dir).unwrap();
    dir
}

/// Runs a program and returns (success, stdout, stderr).
fn run(dir: &PathBuf, program: &str, args: &[&str], stdin: &str) -> (bool, String, String) {
    let mut child = Command::new(program)
        .args(args)
        .current_dir(dir)
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap_or_else(|e| panic!("{program}: {e}"));
    // Programs that do not read their input may exit before this write.
    let _ = child.stdin.take().unwrap().write_all(stdin.as_bytes());
    let out = child.wait_with_output().unwrap();
    (
        out.status.success(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

const SEAL: &str = env!("CARGO_BIN_EXE_seal");

#[test]
fn encrypt_and_decrypt_files() {
    let dir = workdir("encrypt");
    fs::write(dir.join("plain"), "the plan").unwrap();
    assert!(
        run(
            &dir,
            SEAL,
            &["encrypt", "plain", "sealed"],
            "correct horse\n"
        )
        .0
    );
    assert!(run(&dir, SEAL, &["decrypt", "sealed", "out"], "correct horse\n").0);
    assert_eq!(fs::read_to_string(dir.join("out")).unwrap(), "the plan");

    let (ok, _, err) = run(&dir, SEAL, &["decrypt", "sealed", "bad"], "wrong\n");
    assert_eq!(
        (ok, err.as_str()),
        (false, "seal: wrong password, or the file was modified\n")
    );
    assert!(
        !dir.join("bad").exists() && !dir.join("bad.partial").exists(),
        "nothing is left behind"
    );
}

#[test]
fn hashes_match_openssl() {
    let dir = workdir("hash");
    fs::write(dir.join("data"), vec![7u8; 200_000]).unwrap();
    let (_, ours, _) = run(&dir, SEAL, &["sha256", "data"], "");
    let (_, theirs, _) = run(&dir, "openssl", &["dgst", "-sha256", "-r", "data"], "");
    assert_eq!(ours.split(' ').next(), theirs.split(' ').next());
}

#[test]
fn signatures_work_both_ways_with_openssl() {
    let dir = workdir("sign");
    fs::write(dir.join("msg"), "release 1.0").unwrap();
    assert!(run(&dir, SEAL, &["keygen", "ours"], "").0);
    let mode = fs::metadata(dir.join("ours.key"))
        .unwrap()
        .permissions()
        .mode();
    assert_eq!(mode & 0o777, 0o600);
    assert!(
        !run(&dir, SEAL, &["keygen", "ours"], "").0,
        "never overwrites a key"
    );

    assert!(run(&dir, SEAL, &["sign", "ours.key", "msg"], "").0);
    let verify = [
        "pkeyutl", "-verify", "-pubin", "-inkey", "ours.pub", "-rawin", "-in", "msg", "-sigfile",
        "msg.sig",
    ];
    let (ok, out, err) = run(&dir, "openssl", &verify, "");
    assert!(ok, "{out}{err}");

    // And back: OpenSSL makes the key and the signature.
    let steps: [&[&str]; 3] = [
        &["genpkey", "-algorithm", "ed25519", "-out", "theirs.key"],
        &["pkey", "-in", "theirs.key", "-pubout", "-out", "theirs.pub"],
        &[
            "pkeyutl",
            "-sign",
            "-inkey",
            "theirs.key",
            "-rawin",
            "-in",
            "msg",
            "-out",
            "theirs.sig",
        ],
    ];
    for step in steps {
        let (ok, _, err) = run(&dir, "openssl", step, "");
        assert!(ok, "{step:?}: {err}");
    }
    assert!(
        run(
            &dir,
            SEAL,
            &["verify", "theirs.pub", "msg", "theirs.sig"],
            ""
        )
        .0
    );
    // Ed25519 is deterministic: the same key and message, the same bytes.
    assert!(run(&dir, SEAL, &["sign", "theirs.key", "msg"], "").0);
    assert_eq!(
        fs::read(dir.join("msg.sig")).unwrap(),
        fs::read(dir.join("theirs.sig")).unwrap()
    );

    fs::write(dir.join("msg"), "release 6.6").unwrap();
    let (ok, _, err) = run(
        &dir,
        SEAL,
        &["verify", "theirs.pub", "msg", "theirs.sig"],
        "",
    );
    assert_eq!(
        (ok, err.as_str()),
        (false, "seal: the signature does not match\n")
    );
}

#[test]
fn stored_passwords() {
    let dir = workdir("passwd");
    let (_, hash, _) = run(&dir, SEAL, &["passwd"], "hunter2\n");
    let hash = hash.trim();
    assert!(hash.starts_with("$argon2id$"), "{hash}");
    assert!(run(&dir, SEAL, &["check", hash], "hunter2\n").0);
    assert!(!run(&dir, SEAL, &["check", hash], "hunter3\n").0);
}
