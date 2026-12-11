use std::path::{Path, PathBuf};
use std::process::Command;

fn confget(dir: &Path, args: &[&str]) -> (i32, String, String) {
    let out = Command::new(env!("CARGO_BIN_EXE_confget"))
        .current_dir(dir)
        .args(args)
        .output()
        .unwrap();
    (
        out.status.code().unwrap(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

/// A directory with test files, deleted when the test ends (even if it fails).
struct TempDir(PathBuf);

impl TempDir {
    fn new(name: &str, files: &[(&str, &str)]) -> TempDir {
        let dir = std::env::temp_dir().join(format!("confget-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        for (file, text) in files {
            std::fs::write(dir.join(file), text).unwrap();
        }
        TempDir(dir)
    }
}

impl Drop for TempDir {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

#[test]
fn values_and_types() {
    let t = TempDir::new(
        "values",
        &[
            (
                "app.ini",
                "include = common.ini\n[server]\nport = 8080\nhost = \"0.0.0.0\"\n",
            ),
            ("common.ini", "[log]\nlevel = 3\n"),
        ],
    );
    assert_eq!(
        confget(&t.0, &["app.ini", "server.port", "uint"]),
        (0, "8080\n".into(), "".into())
    );
    assert_eq!(
        confget(&t.0, &["app.ini", "server.host"]),
        (0, "0.0.0.0\n".into(), "".into())
    );
    assert_eq!(
        confget(&t.0, &["app.ini"]).1,
        "log.level = 3\nserver.host = 0.0.0.0\nserver.port = 8080\n"
    );
}

#[test]
fn errors_show_the_whole_chain() {
    let t = TempDir::new(
        "errors",
        &[
            ("app.ini", "[server]\nhost = \"0.0.0.0\"\n"),
            ("top.ini", "include = bad.ini\n"),
            ("bad.ini", "x = 1\n[broken\n"),
            ("c1.ini", "include = c2.ini\n"),
            ("c2.ini", "include = c1.ini\n"),
        ],
    );
    let cases: [(&[&str], &str); 7] = [
        (
            &["app.ini", "server.host", "int"],
            "`server.host` has an invalid value \"0.0.0.0\": invalid digit found in string",
        ),
        (&["app.ini", "server.port"], "`server.port` is not set"),
        (
            &["app.ini", "server.host", "date"],
            "unknown type `date` (str, int, uint, float, bool)",
        ),
        (
            &["missing.ini"],
            "loading configuration from missing.ini: cannot read missing.ini: No such file or directory (os error 2)",
        ),
        (
            &["top.ini"],
            "loading configuration from top.ini: top.ini:1: in included file: bad.ini:2: unterminated section header",
        ),
        (
            &["c1.ini"],
            "loading configuration from c1.ini: include cycle: c1.ini -> c2.ini -> c1.ini",
        ),
        (&[], "usage: confget FILE [KEY [str|int|uint|float|bool]]"),
    ];
    for (args, message) in cases {
        let (code, out, err) = confget(&t.0, args);
        assert_eq!(code, 1, "{args:?}");
        assert!(out.is_empty(), "{args:?}");
        assert_eq!(err, format!("confget: {message}\n"), "{args:?}");
    }
}
