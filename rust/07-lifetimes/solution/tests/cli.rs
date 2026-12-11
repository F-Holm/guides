use std::io::Write;
use std::process::{Command, Stdio};

fn tmpl(args: &[&str], stdin: &str) -> (i32, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_tmpl"))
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
fn renders() {
    let (code, out, _) = tmpl(
        &["-", "name=ada", "amount=<5>"],
        "Hello {{ name | upper }}, you owe {{ amount }}.\n",
    );
    assert_eq!((code, out.as_str()), (0, "Hello ADA, you owe &lt;5&gt;.\n"));
}

#[test]
fn lists_variables() {
    let (code, out, _) = tmpl(&["--vars", "-"], "{{ b }} {{ a }} {{ b | raw }}");
    assert_eq!((code, out.as_str()), (0, "b\na\n"));
}

#[test]
fn errors() {
    for (args, input, code, message) in [
        (
            &["-", "a=1"][..],
            "{{ a }}{{ b }}",
            1,
            "tmpl: -: no value for `b`\n",
        ),
        (
            &["-"][..],
            "text {{ open",
            1,
            "tmpl: -: unclosed {{ at byte 5\n",
        ),
        (
            &["-", "x"][..],
            "",
            2,
            "tmpl: expected key=value, got `x`\n",
        ),
        (
            &["/nonexistent"][..],
            "",
            1,
            "tmpl: /nonexistent: No such file or directory (os error 2)\n",
        ),
        (
            &[][..],
            "",
            2,
            "usage: tmpl [--vars] TEMPLATE [key=value...]\n",
        ),
    ] {
        let (c, out, err) = tmpl(args, input);
        assert_eq!(
            (c, out.as_str(), err.as_str()),
            (code, "", message),
            "{args:?}"
        );
    }
}
