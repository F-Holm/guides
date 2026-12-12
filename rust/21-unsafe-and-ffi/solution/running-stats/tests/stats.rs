//! The library from Rust, through its C interface, and from a C program.
use std::ffi::CStr;
use std::path::Path;
use std::process::Command;
use std::ptr;

use running_stats::Stats;
use running_stats::ffi::*;

const VALUES: [f64; 8] = [2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0];

#[test]
fn from_rust() {
    let mut s = Stats::default();
    assert_eq!((s.mean(), s.variance()), (None, None));
    VALUES.iter().for_each(|&x| s.push(x));
    assert_eq!(s.mean(), Some(5.0));
    assert!((s.variance().unwrap() - 32.0 / 7.0).abs() < 1e-12);
    assert_eq!(s.range(), Some((2.0, 9.0)));
}

fn last_error() -> String {
    // SAFETY: a null-terminated string, valid until the next error.
    unsafe { CStr::from_ptr(rs_last_error()) }
        .to_str()
        .unwrap()
        .to_string()
}

/// The same calls that C would make. Miri can check these.
#[test]
fn through_the_c_interface() {
    let nan = f64::NAN;
    let mut out = RsSummary {
        count: 0,
        mean: 0.0,
        variance: 0.0,
        min: 0.0,
        max: 0.0,
    };
    // SAFETY: each pointer is NULL where that is allowed, or comes from the
    // matching function, or from a live variable.
    unsafe {
        let s = rs_new();
        assert_eq!(rs_summary(s, &mut out), RsStatus::Empty);
        assert_eq!(rs_push(s, ptr::null(), 0), RsStatus::Ok);
        assert_eq!(rs_push(s, ptr::null(), 1), RsStatus::Null);
        assert_eq!(last_error(), "values is NULL");
        assert_eq!(rs_push(s, VALUES.as_ptr(), VALUES.len()), RsStatus::Ok);
        assert_eq!(rs_push(s, &nan, 1), RsStatus::Invalid);
        assert_eq!(last_error(), "not a finite number: NaN");
        assert_eq!(rs_summary(s, &mut out), RsStatus::Ok);
        assert_eq!((out.count, out.mean, out.max), (8, 5.0, 9.0));
        let text = rs_describe(s);
        assert_eq!(
            CStr::from_ptr(text).to_str().unwrap(),
            "n=8 mean=5.000 sd=2.138"
        );
        rs_string_free(text);
        rs_free(s);
        rs_free(ptr::null_mut());
        rs_string_free(ptr::null_mut());
        assert!(rs_describe(ptr::null()).is_null());
    }
}

/// Compiles `c/main.c` against the header and the static library.
#[test]
#[cfg_attr(miri, ignore = "Miri cannot run other programs")]
fn from_c() {
    let root = Path::new(env!("CARGO_MANIFEST_DIR"));
    // This test is target/PROFILE/deps/stats-HASH, next to the library.
    let deps = std::env::current_exe()
        .unwrap()
        .parent()
        .unwrap()
        .to_path_buf();
    let program = deps.join("stats-from-c");
    let status = Command::new("cc")
        .args(["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"])
        .arg("-I")
        .arg(root.join("include"))
        .arg(root.join("c/main.c"))
        .arg(deps.join("librunning_stats.a"))
        .args(["-lpthread", "-ldl", "-lm", "-o"])
        .arg(&program)
        .status()
        .unwrap();
    assert!(status.success());
    let out = Command::new(&program).output().unwrap();
    assert!(out.status.success());
    assert_eq!(
        String::from_utf8(out.stdout).unwrap(),
        "empty: no values\n\
         count=8 mean=5 variance=4.5714 range=2..9\n\
         invalid: not a finite number: NaN\n\
         null: stats is NULL\n\
         n=8 mean=5.000 sd=2.138\n"
    );
}
