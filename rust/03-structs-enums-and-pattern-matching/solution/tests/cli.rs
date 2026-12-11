use std::io::Write;
use std::process::{Command, Stdio};

/// Runs calc with `input` on stdin (a pipe, so no prompt is printed).
fn calc(input: &str) -> (bool, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_calc"))
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    child
        .stdin
        .take()
        .unwrap()
        .write_all(input.as_bytes())
        .unwrap();
    let out = child.wait_with_output().unwrap();
    (
        out.status.success(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

#[test]
fn session() {
    let (ok, out, err) = calc("let r = 2\n\npi * r ^ 2\n:simplify x * 1 + 2 * 3\n:vars\n");
    assert!(ok, "{err}");
    assert_eq!(
        out,
        "r = 2\n12.566370614359172\nx + 6\ne = 2.718281828459045\npi = 3.141592653589793\nr = 2\n"
    );
}

#[test]
fn errors_point_at_the_problem() {
    let (ok, out, err) = calc("1 + 1\n2 $ 3\nlet x = (1\n:tree 1 +* 2\n");
    assert!(!ok);
    assert_eq!(out, "2\n");
    assert_eq!(
        err,
        "error: unexpected character '$'\n  2 $ 3\n    ^\n\
         error: unexpected end of input\n  let x = (1\n             ^\n\
         error: unexpected '*'\n  :tree 1 +* 2\n           ^\n"
    );
}

#[test]
fn tree() {
    let (ok, out, _) = calc(":tree -x\n");
    assert!(ok);
    assert_eq!(out, "Neg(\n    Var(\n        \"x\",\n    ),\n)\n");
}
