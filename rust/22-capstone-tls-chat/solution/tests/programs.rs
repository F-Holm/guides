//! The two programs, end to end, and `openssl s_client` as another client.
mod common;

use std::io::{BufRead, BufReader, Read, Write};
use std::path::Path;
use std::process::{Child, ChildStdin, ChildStdout, Command, Output, Stdio};

/// Kills the process if the test fails before it ends.
struct Guard(Child);

impl Drop for Guard {
    fn drop(&mut self) {
        let _ = self.0.kill();
        let _ = self.0.wait();
    }
}

struct Chat {
    process: Guard,
    input: Option<ChildStdin>,
    output: BufReader<ChildStdout>,
}

impl Chat {
    fn line(&mut self) -> String {
        let mut line = String::new();
        self.output.read_line(&mut line).unwrap();
        line.trim_end().to_string()
    }
}

fn chat(certs: &Path, user: &str, port: &str) -> Chat {
    let mut process = Command::new(env!("CARGO_BIN_EXE_chat"))
        .current_dir(certs)
        .args([
            "-C",
            "ca.pem",
            "-c",
            &format!("{user}.pem"),
            "-K",
            &format!("{user}.key"),
            "localhost",
            port,
        ])
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    let (input, output) = (
        process.stdin.take(),
        BufReader::new(process.stdout.take().unwrap()),
    );
    Chat {
        process: Guard(process),
        input,
        output,
    }
}

/// Runs a program with this input, until it ends.
fn run(command: &mut Command, input: &str) -> Output {
    let mut child = command
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    let _ = child.stdin.take().unwrap().write_all(input.as_bytes());
    child.wait_with_output().unwrap()
}

#[test]
fn a_session_with_the_programs() {
    let certs = common::certificates("programs", &["alice", "bob"]);
    let mut server = Guard(
        Command::new(env!("CARGO_BIN_EXE_chatd"))
            .current_dir(&certs)
            .args([
                "-c",
                "server.pem",
                "-k",
                "server.key",
                "-a",
                "ca.pem",
                "-H",
                "127.0.0.1",
                "-p",
                "0",
            ])
            .env_remove("RUST_LOG")
            .stdout(Stdio::piped())
            .stderr(Stdio::piped())
            .spawn()
            .unwrap(),
    );
    let mut first = String::new();
    BufReader::new(server.0.stdout.take().unwrap())
        .read_line(&mut first)
        .unwrap();
    let port = first
        .trim()
        .strip_prefix("listening on 127.0.0.1:")
        .expect(&first);

    let mut bob = chat(&certs, "bob", port);
    assert_eq!(bob.line(), "* welcome, bob; you are in #lobby");

    // At the end of its input, the client quits, and prints what is left.
    let mut alice = chat(&certs, "alice", port);
    alice
        .input
        .take()
        .unwrap()
        .write_all(b"hello\n/who\n")
        .unwrap();
    let mut said = String::new();
    alice.output.read_to_string(&mut said).unwrap();
    assert_eq!(
        said,
        "* welcome, alice; you are in #lobby\n<alice> hello\n* in #lobby: alice bob\n* bye\n"
    );
    assert!(alice.process.0.wait().unwrap().success());
    assert_eq!(
        [bob.line(), bob.line(), bob.line()],
        [
            "* alice joined #lobby",
            "<alice> hello",
            "* alice left #lobby"
        ]
    );

    // Another implementation of TLS.
    let mut openssl = Command::new("openssl");
    openssl.current_dir(&certs).args([
        "s_client",
        "-connect",
        &format!("127.0.0.1:{port}"),
        "-CAfile",
        "ca.pem",
    ]);
    openssl.args([
        "-cert",
        "alice.pem",
        "-key",
        "alice.key",
        "-verify_return_error",
        "-quiet",
    ]);
    let out = run(&mut openssl, "/who\n/quit\n");
    let out = String::from_utf8_lossy(&out.stdout).into_owned();
    assert!(out.ends_with("* in #lobby: alice bob\n* bye\n"), "{out}");

    let mut mallory = chat(&certs, "mallory", port);
    assert_eq!(mallory.process.0.wait().unwrap().code(), Some(1));
    let mut error = String::new();
    mallory
        .process
        .0
        .stderr
        .take()
        .unwrap()
        .read_to_string(&mut error)
        .unwrap();
    assert!(
        error.starts_with("chat: ") && error.contains("received fatal alert"),
        "{error}"
    );

    // SIGTERM: the users are told, and the server ends in order.
    let pid = server.0.id().to_string();
    assert!(
        Command::new("kill")
            .args(["-TERM", &pid])
            .status()
            .unwrap()
            .success()
    );
    assert!(server.0.wait().unwrap().success());
    let mut log = String::new();
    server
        .0
        .stderr
        .take()
        .unwrap()
        .read_to_string(&mut log)
        .unwrap();
    assert!(
        log.trim_end()
            .ends_with("stopped: 4 connection(s), 3 login(s), 0 too slow, 5 line(s)"),
        "{log}"
    );
    assert_eq!(
        [bob.line(), bob.line()],
        ["* alice joined #lobby", "* alice left #lobby"]
    );
    assert_eq!(bob.line(), "* server shutting down");
    // bob's input is still open: the client must end anyway.
    assert!(bob.process.0.wait().unwrap().success());
    assert!(bob.input.is_some());
}

#[test]
fn startup_errors() {
    let certs = common::certificates("startup", &[]);
    let chatd = |args: &[&str]| {
        let out = Command::new(env!("CARGO_BIN_EXE_chatd"))
            .current_dir(&certs)
            .args(args)
            .output()
            .unwrap();
        (out.status.code(), String::from_utf8(out.stderr).unwrap())
    };
    let (code, error) = chatd(&["-c", "nope.pem", "-k", "server.key", "-a", "ca.pem"]);
    assert_eq!(code, Some(1));
    assert!(
        error.starts_with("chatd: cannot read nope.pem: "),
        "{error}"
    );
    let (code, error) = chatd(&["-c", "server.pem", "-k", "ca.key", "-a", "ca.pem"]);
    assert_eq!(code, Some(1));
    assert!(
        error.starts_with("chatd: cannot use server.pem with ca.key: "),
        "{error}"
    );
    assert_eq!(chatd(&["-c", "server.pem"]).0, Some(2));
}
