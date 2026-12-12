//! The program from outside: arguments, output, errors and exit codes.
use std::io::{BufRead, BufReader};
use std::process::{Command as Process, Stdio};

use assert_cmd::Command;
use predicates::prelude::*;

const LOG: &str = "tests/data/app.jsonl";

fn jl(args: &[&str]) -> Command {
    let mut c = Command::cargo_bin("jl").unwrap();
    // The developer's environment must not change the results.
    c.env_remove("JL_COLOR")
        .env_remove("NO_COLOR")
        .env_remove("CLICOLOR_FORCE")
        .args(args);
    c
}

#[test]
fn exit_codes_follow_grep() {
    jl(&["-q", "grep", "-w", "level=error", LOG])
        .assert()
        .code(0);
    jl(&["-q", "grep", "-w", "level=fatal", LOG])
        .assert()
        .code(1)
        .stdout("");
    jl(&["grep", "no-such-file"])
        .assert()
        .code(2)
        .stdout("")
        .stderr("jl: cannot open no-such-file: No such file or directory (os error 2)\n");
    jl(&["grep", "--nope"])
        .assert()
        .code(2)
        .stderr(predicate::str::contains("unexpected argument '--nope'"));
    jl(&["--version"]).assert().code(0).stdout("jl 0.1.0\n");
}

#[test]
fn reads_standard_input_among_files() {
    let line = "{\"level\":\"error\",\"msg\":\"from stdin\"}\n";
    jl(&["grep"])
        .write_stdin(line)
        .assert()
        .success()
        .stdout(line);
    jl(&[
        "-q",
        "grep",
        "-w",
        "level=error",
        "-f",
        "msg",
        "-o",
        "tsv",
        LOG,
        "-",
    ])
    .write_stdin(line)
    .assert()
    .stdout("request\nfrom stdin\n");
}

#[test]
fn invalid_lines() {
    let warning = predicate::str::contains(
        "jl: tests/data/app.jsonl:5: expected value at line 1 column 1 (skipped)",
    );
    jl(&["count", "-b", "level", LOG])
        .assert()
        .success()
        .stderr(warning);
    jl(&["count", "-b", "level", LOG, "--quiet"])
        .assert()
        .success()
        .stderr("");
    jl(&["count", "-b", "level", LOG, "--strict"])
        .assert()
        .code(2)
        .stdout("");
}

#[test]
fn colors_only_when_wanted() {
    let args = ["-q", "count", "-b", "level", LOG];
    let colored = predicate::str::contains("\x1b[36minfo\x1b[0m");
    // The output is not a terminal here, so `auto` means none.
    jl(&args).assert().stdout(colored.clone().not());
    jl(&args)
        .arg("--color=always")
        .assert()
        .stdout(colored.clone());
    jl(&args)
        .env("JL_COLOR", "always")
        .assert()
        .stdout(colored.clone());
    // An argument wins over the environment.
    jl(&args)
        .env("JL_COLOR", "always")
        .arg("--color=never")
        .assert()
        .stdout(colored.not());
}

#[test]
fn a_closed_pipe_is_not_an_error() {
    let dir = std::path::Path::new(env!("CARGO_TARGET_TMPDIR"));
    let path = dir.join("long.jsonl");
    std::fs::write(&path, "{\"a\":1}\n".repeat(200_000)).unwrap();
    let mut child = Process::new(env!("CARGO_BIN_EXE_jl"))
        .arg("grep")
        .arg(&path)
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .spawn()
        .unwrap();
    // Like `head -1`: read a line, and close.
    let mut line = String::new();
    BufReader::new(child.stdout.take().unwrap())
        .read_line(&mut line)
        .unwrap();
    let out = child.wait_with_output().unwrap();
    assert_eq!((line.as_str(), out.status.code()), ("{\"a\":1}\n", Some(0)));
    assert!(
        out.stderr.is_empty(),
        "{}",
        String::from_utf8_lossy(&out.stderr)
    );
}

/// Runs the console examples of `tests/cmd/*.md` and compares the output.
/// After an intended change: `TRYCMD=overwrite cargo test`.
#[test]
fn documented_examples() {
    trycmd::TestCases::new().case("tests/cmd/*.md");
}
