use std::io::Write;
use std::process::{Command, Stdio};

fn run(args: &[&str], stdin: &str) -> (Option<i32>, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_textstat"))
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
        out.status.code(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

#[test]
fn stdin() {
    let (code, out, _) = run(&[], "The cat.\nthe CAT and the dog\n");
    assert_eq!(code, Some(0));
    assert_eq!(
        out,
        "lines: 2\nwords: 7\nlongest line: \"the cat and the dog\"\n     3 the\n     2 cat\n     1 and\n     1 dog\n"
    );
}

#[test]
fn files() {
    let dir = std::env::temp_dir().join(format!("textstat-test-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let a = dir.join("a.txt");
    std::fs::write(&a, "x y\n").unwrap();
    let a = a.to_str().unwrap();
    let (code, out, _) = run(&[a, a], "");
    assert_eq!(code, Some(0));
    assert!(out.starts_with("lines: 2\nwords: 4\n"), "{out}");
    std::fs::remove_dir_all(&dir).unwrap();
}

#[test]
fn missing_file() {
    let (code, out, err) = run(&["/nonexistent/file"], "");
    assert_eq!(code, Some(1));
    assert!(out.is_empty());
    assert_eq!(
        err,
        "textstat: /nonexistent/file: No such file or directory (os error 2)\n"
    );
}
