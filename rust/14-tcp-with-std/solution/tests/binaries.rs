//! The two programs, end to end: start pasted, use paste, stop with SIGINT.
use std::io::Write;
use std::net::{TcpListener, TcpStream};
use std::process::{Command, Stdio};
use std::thread;
use std::time::{Duration, Instant};

fn free_port() -> u16 {
    TcpListener::bind("127.0.0.1:0")
        .unwrap()
        .local_addr()
        .unwrap()
        .port()
}

fn paste(addr: &str, args: &[&str], stdin: &str) -> (bool, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_paste"))
        .args(["--addr", addr])
        .args(args)
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    child
        .stdin
        .take()
        .unwrap()
        .write_all(stdin.as_bytes())
        .unwrap();
    let out = child.wait_with_output().unwrap();
    (
        out.status.success(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

#[test]
fn put_get_list_and_stop() {
    let addr = format!("127.0.0.1:{}", free_port());
    let server = Command::new(env!("CARGO_BIN_EXE_pasted"))
        .arg(&addr)
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    let deadline = Instant::now() + Duration::from_secs(5);
    while TcpStream::connect(&addr).is_err() {
        assert!(Instant::now() < deadline, "the server did not start");
        thread::sleep(Duration::from_millis(20));
    }
    assert_eq!(
        paste(&addr, &["put"], "first\n"),
        (true, "1\n".into(), String::new())
    );
    assert_eq!(
        paste(&addr, &["put"], "second\n"),
        (true, "2\n".into(), String::new())
    );
    assert_eq!(
        paste(&addr, &["get", "2"], ""),
        (true, "second\n".into(), String::new())
    );
    assert_eq!(
        paste(&addr, &["list"], ""),
        (true, "1\n2\n".into(), String::new())
    );
    assert_eq!(
        paste(&addr, &["get", "7"], ""),
        (false, String::new(), "paste: no paste 7\n".into())
    );

    let status = Command::new("kill")
        .args(["-INT", &server.id().to_string()])
        .status()
        .unwrap();
    assert!(status.success());
    let out = server.wait_with_output().unwrap();
    assert!(out.status.success());
    let log = String::from_utf8(out.stderr).unwrap();
    assert!(
        log.starts_with(&format!("pasted: listening on {addr}\n")),
        "{log}"
    );
    assert!(
        log.ends_with("pasted: stopped after 5 request(s)\n"),
        "{log}"
    );
}
