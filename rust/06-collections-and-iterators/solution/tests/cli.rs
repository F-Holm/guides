use std::io::Write;
use std::process::{Command, Stdio};

const LOG: &str = concat!(env!("CARGO_MANIFEST_DIR"), "/tests/data/access.log");

fn logstat(args: &[&str], stdin: &str) -> (i32, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_logstat"))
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
        out.status.code().unwrap(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

#[test]
fn sample_log() {
    let (code, out, err) = logstat(&["--top", "2", LOG], "");
    assert_eq!((code, err.as_str()), (0, ""));
    assert_eq!(
        out,
        "requests:       11\n\
         unique clients: 3\n\
         bytes sent:     11210\n\
         status:         2xx 5, 3xx 1, 4xx 4, 5xx 1\n\
         methods:        GET 8, HEAD 1, POST 2\n\
         response size:  p50 153, p99 5120\n\
         busiest minute: 8 requests from 2026-10-10 13:55:36\n\
         top paths:\n\
         \x20      3  /\n\
         \x20      2  /api/items\n\
         top 404s:\n\
         \x20      2  /wp-login.php\n\
         \x20      1  /.env\n"
    );
}

#[test]
fn bad_lines_are_reported_and_skipped() {
    let log = std::fs::read_to_string(LOG).unwrap();
    let input = format!("not a log line\n{}", log.lines().next().unwrap());
    let (code, out, err) = logstat(&[], &input);
    assert_eq!(code, 1);
    assert_eq!(err, "logstat: <stdin>: line 1: no [timestamp]\n");
    assert!(out.starts_with("requests:       1\n"), "{out}");
}

#[test]
fn empty_input_and_usage() {
    let (code, out, _) = logstat(&[], "");
    assert_eq!(code, 0);
    assert_eq!(
        out,
        "requests:       0\nunique clients: 0\nbytes sent:     0\nstatus:         \nmethods:        \n"
    );
    assert_eq!(logstat(&["--top", "x"], "").0, 2);
}
