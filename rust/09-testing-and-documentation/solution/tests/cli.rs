mod common;

use common::semcheck;

const VERSIONS: &str = "1.2.0\n1.10.0\n2.0.0\n1.11.0-beta.1\n\n0.9.0\n";

#[test]
fn filters_and_sorts() {
    let r = semcheck(&["^1.2"], VERSIONS);
    assert_eq!((r.code, r.stdout.as_str()), (0, "1.2.0\n1.10.0\n"));
}

#[test]
fn max_from_arguments() {
    let r = semcheck(
        &[
            "--max",
            ">=1.0.0-beta",
            "1.0.0-alpha",
            "1.0.0-rc.1",
            "0.5.0",
        ],
        "",
    );
    assert_eq!((r.code, r.stdout.as_str()), (0, "1.0.0-rc.1\n"));
}

#[test]
fn no_match_and_errors() {
    assert_eq!(semcheck(&["^3"], VERSIONS).code, 1);
    let r = semcheck(&[">=1.*"], "");
    assert_eq!(
        (r.code, r.stderr.as_str()),
        (
            2,
            "semcheck: invalid version \">=1.*\": a wildcard with an operator\n"
        )
    );
    let r = semcheck(&["*", "1.2"], "");
    assert_eq!(
        (r.code, r.stderr.as_str()),
        (
            2,
            "semcheck: invalid version \"1.2\": expected MAJOR.MINOR.PATCH\n"
        )
    );
}
