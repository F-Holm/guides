//! The configuration through every format: round trips, defaults, errors.
use std::process::Command;
use std::time::Duration;

use confconv::{Format, Service, Version, parse, render};
use serde_json::json;

const SHOP: &str = include_str!("../data/shop.toml");

fn minimal(extra: &str) -> String {
    format!(r#"{{"name": "x", "version": "1.0.0", "timeout": 5, "listen": "[::1]:80"{extra}}}"#)
}

fn json_error(text: &str) -> String {
    parse(text, Format::Json).unwrap_err().to_string()
}

#[test]
fn reads_toml() {
    let c = parse(SHOP, Format::Toml).unwrap();
    assert_eq!(
        c.version,
        Version {
            major: 1,
            minor: 4,
            patch: 2
        }
    );
    assert_eq!(c.timeout, Duration::from_secs(90));
    assert_eq!(c.workers, 4, "the default");
    assert_eq!(
        c.services[1],
        Service::Worker {
            queue: "emails".into(),
            concurrency: 1
        }
    );
}

#[test]
fn round_trips() {
    let c = parse(SHOP, Format::Toml).unwrap();
    for format in [Format::Json, Format::Toml] {
        let text = render(&c, format).unwrap();
        assert_eq!(parse(&text, format).unwrap(), c, "{format:?}");
        // Rendering is stable: the same value always gives the same text.
        assert_eq!(
            render(&parse(&text, format).unwrap(), format).unwrap(),
            text
        );
    }
}

#[test]
fn defaults_and_skipped_fields() {
    let c = parse(&minimal(""), Format::Json).unwrap();
    let v = serde_json::to_value(&c).unwrap();
    assert_eq!(
        v,
        // No "env": it is empty.
        json!({"name": "x", "version": "1.0.0", "timeout": "5s", "listen": "[::1]:80", "workers": 4, "service": []})
    );
    let c = parse(
        &minimal(r#", "service": [{"kind": "http", "port": 1}]"#),
        Format::Json,
    )
    .unwrap();
    assert_eq!(
        serde_json::to_value(&c.services).unwrap(),
        json!([{"kind": "http", "port": 1}])
    );
}

#[test]
fn errors_say_what_and_where() {
    let e = json_error(&minimal(r#", "wrokers": 2"#));
    assert!(
        e.starts_with("unknown field `wrokers`, expected one of `name`"),
        "{e}"
    );
    let e = json_error(&minimal(r#", "workers": 70000"#));
    assert!(
        e.starts_with("invalid value: integer `70000`, expected u16 at line 1"),
        "{e}"
    );
    let e = json_error(&minimal(r#", "service": [{"kind": "ftp"}]"#));
    assert!(
        e.starts_with("unknown variant `ftp`, expected one of `http`, `worker`, `cron`"),
        "{e}"
    );
    let e = json_error(r#"{"name": "x"}"#);
    assert_eq!(e, "missing field `version` at line 1 column 13");
    let e = json_error(&minimal("").replace("1.0.0", "1.0"));
    assert!(
        e.starts_with("expected MAJOR.MINOR.PATCH, got \"1.0\""),
        "{e}"
    );
    let e = json_error(&minimal("").replace("5,", "-5,"));
    assert!(e.starts_with("a duration cannot be negative"), "{e}");
    let e = json_error(&minimal("").replace("5,", "true,"));
    assert!(
        e.starts_with("invalid type: boolean `true`, expected a duration like"),
        "{e}"
    );
}

#[test]
fn env_is_write_only() {
    let c = parse(SHOP, Format::Toml).unwrap();
    let text = render(&c, Format::Env).unwrap();
    assert!(
        text.contains("APP_SERVICE_2_SCHEDULE='0 3 * * *'\n"),
        "{text}"
    );
    assert!(parse(&text, Format::Env).is_err());
}

/// The best judge of shell quoting is a shell.
#[test]
fn a_shell_reads_the_env_output() {
    let c = parse(SHOP, Format::Toml).unwrap();
    let script = format!(
        "{}printf %s \"$APP_ENV_GREETING\"",
        render(&c, Format::Env).unwrap()
    );
    let out = Command::new("sh").arg("-c").arg(script).output().unwrap();
    assert_eq!(String::from_utf8(out.stdout).unwrap(), "it's open");
}

#[test]
fn the_binary() {
    let run = |args: &[&str]| {
        let out = Command::new(env!("CARGO_BIN_EXE_confconv"))
            .args(args)
            .output()
            .unwrap();
        (
            out.status.code(),
            String::from_utf8(out.stdout).unwrap(),
            String::from_utf8(out.stderr).unwrap(),
        )
    };
    let (code, out, _) = run(&["data/shop.toml", "json"]);
    assert_eq!(code, Some(0));
    assert_eq!(
        parse(&out, Format::Json).unwrap(),
        parse(SHOP, Format::Toml).unwrap()
    );
    let (code, out, err) = run(&["data/typo.toml", "json"]);
    assert_eq!((code, out.as_str()), (Some(1), ""));
    assert!(
        err.contains("line 5") && err.contains("unknown field `worker`"),
        "{err}"
    );
    assert_eq!(run(&["data/shop.toml"]).0, Some(2));
    assert_eq!(
        run(&["data/shop.toml", "xml"]).2,
        "confconv: unknown format \"xml\" (json, toml, env)\n"
    );
}
