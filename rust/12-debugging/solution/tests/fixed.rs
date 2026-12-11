//! Each program, run on the sample data: the output after the fix.
use std::process::Command;

fn run(bin: &str, arg: Option<&str>) -> (i32, String, String) {
    let mut cmd = Command::new(bin);
    cmd.args(arg);
    let out = cmd.output().unwrap();
    (
        out.status.code().unwrap_or(-1),
        String::from_utf8(out.stdout).unwrap(),
        String::from_utf8(out.stderr).unwrap(),
    )
}

#[test]
fn orders_skips_comments_and_reports_bad_lines() {
    let r = run(env!("CARGO_BIN_EXE_orders"), Some("data/orders.txt"));
    assert_eq!(
        r,
        (
            1,
            "apple 7\npear 3\n".into(),
            "orders: line 8: bad quantity \"x2\"\n".into()
        )
    );
}

#[test]
fn stock_refuses_overselling() {
    let r = run(env!("CARGO_BIN_EXE_stock"), None);
    assert_eq!(
        r,
        (
            1,
            "bolts       10  reorder\nnuts        35\nwashers      8  reorder\n".into(),
            "stock: cannot sell 10 washers: only 8 in stock\n".into()
        )
    );
}

#[test]
fn graph_reports_the_cycle_and_solves_the_fixed_plan() {
    let r = run(env!("CARGO_BIN_EXE_graph"), Some("data/plan.txt"));
    assert_eq!(
        r,
        (
            1,
            String::new(),
            "graph: dependency cycle: lint -> test -> lint\n".into()
        )
    );
    let r = run(env!("CARGO_BIN_EXE_graph"), Some("data/plan-ok.txt"));
    assert_eq!(r.0, 0);
    assert_eq!(
        r.1,
        "build      5\nlint       1\ntest       8\npackage   10\ndeploy    11\n"
    );
}

#[test]
fn relay_finishes() {
    // A deadlock would hang here: nextest or CI timeouts catch it.
    let r = run(env!("CARGO_BIN_EXE_relay"), None);
    assert_eq!(
        r,
        (
            0,
            "10 log entries: 5 sent, 5 received\n".into(),
            String::new()
        )
    );
}

#[test]
fn stats_prints_every_window() {
    let r = run(env!("CARGO_BIN_EXE_stats"), Some("data/temps.txt"));
    assert_eq!(r.0, 0);
    assert_eq!(
        r.1,
        "days 1-3: 13.17\ndays 2-4: 15.00\ndays 3-5: 16.50\ndays 4-6: 17.50\ndays 5-7: 16.83\n"
    );
}
