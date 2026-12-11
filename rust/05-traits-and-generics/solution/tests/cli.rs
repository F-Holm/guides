use std::io::Write;
use std::process::{Command, Stdio};

const INPUT: &str = "# date,category,amount,note\n2026-01-03,food,12.50,Lunch\n2026-01-04,rent,800\n\n2026-01-05,food,7.25,Coffee, cake\n";

fn ledger(args: &[&str], stdin: &str) -> (i32, String, String) {
    let mut child = Command::new(env!("CARGO_BIN_EXE_ledger"))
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
fn text_table() {
    let (code, out, err) = ledger(&[], INPUT);
    assert_eq!(code, 0);
    assert_eq!(
        out,
        "date        category  amount  note\n\
         ----------  --------  ------  ------------\n\
         2026-01-03  food       12.50  Lunch\n\
         2026-01-04  rent      800.00\n\
         2026-01-05  food        7.25  Coffee, cake\n"
    );
    assert_eq!(err, "3 expense(s), total 819.75\n");
}

#[test]
fn summary_as_markdown() {
    let (code, out, _) = ledger(&["--summary", "--format", "md"], INPUT);
    assert_eq!(code, 0);
    assert_eq!(
        out,
        "| category | count | total |\n| --- | ---: | ---: |\n| food | 2 | 19.75 |\n| rent | 1 | 800.00 |\n"
    );
}

#[test]
fn errors() {
    for (args, input, message) in [
        (
            &["--format", "pdf"][..],
            "",
            "ledger: unknown format `pdf` (text, csv, md)\n",
        ),
        (
            &["--verbose"][..],
            "",
            "ledger: unknown option `--verbose`\n",
        ),
        (
            &[][..],
            "2026-01-03,food,12.5x\n",
            "ledger: <stdin>:1: invalid amount \"12.5x\" (expected e.g. 12.50)\n",
        ),
        (
            &[][..],
            "ok,food,1\nbroken\n",
            "ledger: <stdin>:2: expected date,category,amount[,note]\n",
        ),
        (
            &["/nonexistent"][..],
            "",
            "ledger: /nonexistent: No such file or directory (os error 2)\n",
        ),
    ] {
        let (code, out, err) = ledger(args, input);
        assert_eq!(
            (code, out.as_str(), err.as_str()),
            (1, "", message),
            "{args:?}"
        );
    }
}
