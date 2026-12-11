//! Tests for the `kv` binary.
use std::io::Write;
use std::process::{Command, Stdio};

fn kv(args: &[&str], stdin: &str) -> (i32, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_kv"))
        .args(args)
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .expect("spawn kv");
    child
        .stdin
        .take()
        .expect("stdin")
        .write_all(stdin.as_bytes())
        .expect("write");
    let out = child.wait_with_output().expect("wait");
    (
        out.status.code().unwrap_or(-1),
        String::from_utf8_lossy(&out.stdout).into_owned(),
        String::from_utf8_lossy(&out.stderr).into_owned(),
    )
}

#[test]
fn session() {
    let path = std::env::temp_dir().join(format!("kv-cli-{}.kv", std::process::id()));
    let f = path.to_str().expect("utf-8 path");
    assert_eq!(kv(&[f, "set", "user:1", "ada"], "").0, 0);
    assert_eq!(kv(&[f, "set", "user:2", "grace"], "").0, 0);
    assert_eq!(kv(&[f, "set", "zone", "eu"], "").0, 0);
    assert_eq!(
        kv(&[f, "get", "user:2"], ""),
        (0, "grace\n".into(), String::new())
    );
    assert_eq!(
        kv(&[f, "list", "user:"], "").1,
        "user:1\tada\nuser:2\tgrace\n"
    );
    assert_eq!(kv(&[f, "del", "zone"], "").0, 0);
    assert_eq!(
        kv(&[f, "get", "zone"], ""),
        (1, String::new(), "kv: zone: not found\n".into())
    );
    if cfg!(feature = "json") {
        let (_, json, _) = kv(&[f, "export"], "");
        assert_eq!(
            json,
            "{\n  \"user:1\": \"ada\",\n  \"user:2\": \"grace\"\n}\n"
        );
        assert_eq!(kv(&[f, "import"], "{\"only\": \"this\"}").0, 0);
        assert_eq!(kv(&[f, "list"], "").1, "only\tthis\n");
    }
    std::fs::write(&path, "ok\t1\nbad line\n").expect("write");
    let (code, _, err) = kv(&[f, "list"], "");
    assert_eq!(
        (code, err),
        (1, format!("kv: {f}: line 2: expected key<TAB>value\n"))
    );
    std::fs::remove_file(&path).expect("remove");
    assert_eq!(
        kv(&["only-a-file"], "").2,
        format!(
            "kv: {}\n",
            "usage: kv FILE (get KEY | set KEY VALUE | del KEY | list [PREFIX] | export | import)"
        )
    );
}
