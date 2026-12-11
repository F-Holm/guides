//! Integration tests: run the real binaries, as a user would. Cargo builds
//! them first and gives their paths in CARGO_BIN_EXE_<name>.
use std::process::{Command, Output};

fn convert(args: &[&str]) -> Output {
    Command::new(env!("CARGO_BIN_EXE_convert"))
        .args(args)
        .output()
        .unwrap()
}

fn stdout(o: &Output) -> String {
    String::from_utf8_lossy(&o.stdout).into_owned()
}

fn stderr(o: &Output) -> String {
    String::from_utf8_lossy(&o.stderr).into_owned()
}

#[test]
fn conversions() {
    for (args, expected) in [
        (["100", "km", "mi"], "62.1371 mi\n"),
        (["-40", "F", "C"], "-40 C\n"),
        (["0", "C", "K"], "273.15 K\n"),
        (["1", "mi", "ft"], "5280 ft\n"),
        (["1e-3", "km", "m"], "1 m\n"),
    ] {
        let out = convert(&args);
        assert!(out.status.success(), "{args:?}");
        assert_eq!(stdout(&out), expected, "{args:?}");
    }
}

#[test]
fn errors() {
    for (args, message) in [
        (vec!["1", "km", "C"], "convert: cannot convert km to C\n"),
        (vec!["x", "km", "m"], "convert: not a number: 'x'\n"),
        (
            vec!["1", "parsec", "m"],
            "convert: unknown unit 'parsec' (try m km mi ft C F K)\n",
        ),
        (
            vec!["1"],
            "convert: usage: convert <value> <from> <to>   (units: m km mi ft C F K)\n",
        ),
    ] {
        let out = convert(&args);
        assert_eq!(out.status.code(), Some(1), "{args:?}");
        assert_eq!(stderr(&out), message, "{args:?}");
        assert!(out.stdout.is_empty());
    }
}

#[test]
fn buildinfo_matches_the_profile() {
    let out = Command::new(env!("CARGO_BIN_EXE_buildinfo"))
        .output()
        .unwrap();
    let text = stdout(&out);
    assert!(text.starts_with("package:   convert 0.1.0\n"), "{text}");
    // Tests use the dev profile, or release with `cargo test --release`.
    let checks = if cfg!(debug_assertions) {
        "true"
    } else {
        "false"
    };
    assert!(
        text.contains(&format!("overflow-checks:  {checks}")),
        "{text}"
    );
}
