use std::io::Write;
use std::process::{Command, Stdio};

fn vfs(script: &str) -> (i32, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_vfs"))
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    child
        .stdin
        .take()
        .unwrap()
        .write_all(script.as_bytes())
        .unwrap();
    let out = child.wait_with_output().unwrap();
    (
        out.status.code().unwrap(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

#[test]
fn session() {
    let (code, out, err) = vfs(
        "mkdir -p /home/ada/docs\ncd /home/ada\nwrite docs/notes.txt remember the milk\n\
         ln docs/notes.txt todo\nwrite todo remember the eggs\ncat docs/notes.txt\nstat todo\n\
         stat /home\ntree\nls\npwd\ndu /\n",
    );
    assert_eq!((code, err.as_str()), (0, ""));
    assert_eq!(
        out,
        "remember the eggs\n\
         file, 17 bytes, 2 link(s), read 1 time(s)\n\
         directory /home, 1 entries, 1 strong / 1 weak reference(s)\n\
         /\n  home/\n    ada/\n      docs/\n        notes.txt (17 bytes)\n      todo (17 bytes)\n\
         docs/  todo\n/home/ada\n17 bytes\n"
    );
}

#[test]
fn errors() {
    let (code, out, err) = vfs(
        "mkdir -p /a/b\nmv /a /a/b\nrm /a\ncd /a/b\nrm -r /a\ncat /nope\nwrite /a b\ncat /a\nfrob\nmkdir\n",
    );
    assert_eq!(code, 1);
    assert_eq!(out, "");
    assert_eq!(
        err,
        "vfs: mv: /a: cannot move a directory into itself\n\
         vfs: rm: /a: directory not empty\n\
         vfs: rm: /a: contains the current directory\n\
         vfs: cat: /nope: no such file or directory\n\
         vfs: write: /a: is a directory\n\
         vfs: cat: /a: is a directory\n\
         vfs: frob: unknown command (try help)\n\
         vfs: mkdir: usage: mkdir [-p] DIR\n"
    );
}
