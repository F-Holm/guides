use std::path::PathBuf;
use std::process::Command;

/// A directory unique to this test process: tests run in parallel.
fn corpus() -> PathBuf {
    let dir = std::env::temp_dir().join(format!("wordfreq-test-{}", std::process::id()));
    std::fs::create_dir_all(dir.join("sub")).unwrap();
    std::fs::write(dir.join("a.txt"), "the quick brown fox. The lazy dog!").unwrap();
    std::fs::write(dir.join("sub/b.txt"), "the fox, the dog, the end").unwrap();
    dir
}

fn wordfreq(args: &[&str]) -> (bool, String, String) {
    let out = Command::new(env!("CARGO_BIN_EXE_wordfreq"))
        .args(args)
        .output()
        .unwrap();
    (
        out.status.success(),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

#[test]
fn every_mode_prints_the_same_top_words() {
    let dir = corpus();
    let path = dir.to_str().unwrap();
    for mode in ["seq", "scoped", "pool", "rayon", "mutex"] {
        let (ok, out, err) = wordfreq(&["--mode", mode, "--threads", "3", "--top", "3", path]);
        assert!(ok, "{mode}: {err}");
        assert_eq!(
            out, "       5  the\n       2  dog\n       2  fox\n",
            "{mode}"
        );
        assert!(
            err.starts_with("2 files, 59 bytes, 7 distinct words;"),
            "{mode}: {err}"
        );
    }
    std::fs::remove_dir_all(dir).unwrap();
}

#[test]
fn reports_bad_arguments() {
    let (ok, _, err) = wordfreq(&["--mode", "fast", "."]);
    assert!(!ok);
    assert_eq!(
        err,
        "wordfreq: unknown mode \"fast\" (seq, scoped, pool, rayon, mutex)\n"
    );
    let (ok, _, err) = wordfreq(&["/no/such/path"]);
    assert!(!ok);
    assert!(err.starts_with("wordfreq: /no/such/path: "), "{err}");
}
