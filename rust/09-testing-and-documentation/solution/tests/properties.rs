//! Property tests: instead of hand-picked examples, proptest generates
//! hundreds of random inputs and checks that a property holds for each. When
//! one fails, it shrinks the input to a minimal failing case.
use proptest::prelude::*;
use semverlite::{Version, VersionReq};

/// A strategy: how to generate random valid versions.
fn version() -> impl Strategy<Value = Version> {
    let ident = prop_oneof!["[0-9]{1,3}", "[a-zA-Z-][0-9a-zA-Z-]{0,5}"];
    (
        0..20u64,
        0..20u64,
        0..20u64,
        prop::collection::vec(ident, 0..3),
        prop::option::of("[0-9a-zA-Z-]{1,5}"),
    )
        .prop_map(|(ma, mi, pa, pre, build)| {
            let mut s = format!("{ma}.{mi}.{pa}");
            if !pre.is_empty() {
                // Numeric identifiers may not have leading zeros.
                let pre: Vec<String> = pre
                    .into_iter()
                    .map(|p| match p.parse::<u64>() {
                        Ok(n) => n.to_string(),
                        Err(_) => p,
                    })
                    .collect();
                s += &format!("-{}", pre.join("."));
            }
            if let Some(b) = build {
                s += &format!("+{b}");
            }
            s.parse().unwrap()
        })
}

/// Releases only (no pre-release, no build): generating exactly the inputs
/// a property needs works better than generating anything and filtering
/// with `prop_assume!`, which gives up after too many rejections.
fn release() -> impl Strategy<Value = Version> {
    (0..20u64, 0..20u64, 0..20u64).prop_map(|(ma, mi, pa)| Version::new(ma, mi, pa))
}

proptest! {
    // Failing cases are saved next to this file
    // (tests/properties.proptest-regressions) and retried first on every
    // run. Commit that file.
    #![proptest_config(ProptestConfig {
        failure_persistence: Some(Box::new(prop::test_runner::FileFailurePersistence::WithSource("proptest-regressions"))),
        ..ProptestConfig::default()
    })]

    #[test]
    fn display_then_parse_round_trips(v in version()) {
        prop_assert_eq!(v.to_string().parse::<Version>().unwrap(), v);
    }

    #[test]
    fn ord_agrees_with_eq_and_is_antisymmetric(a in version(), b in version()) {
        prop_assert_eq!(a.cmp(&b) == std::cmp::Ordering::Equal, a == b);
        prop_assert_eq!(a.cmp(&b), b.cmp(&a).reverse());
    }

    #[test]
    fn release_is_above_its_prereleases(v in version()) {
        let mut release = v.clone();
        release.pre.clear();
        prop_assert!(v.cmp_precedence(&release).is_le());
    }

    #[test]
    fn caret_matches_same_major_and_not_lower(v in release(), w in release()) {
        prop_assume!(v.major > 0); // rejects about 1 case in 20: fine
        let req: VersionReq = format!("^{}.{}.{}", v.major, v.minor, v.patch).parse().unwrap();
        let expected = w.major == v.major && w.cmp_precedence(&v).is_ge();
        prop_assert_eq!(req.matches(&w), expected, "^{} vs {}", v, w);
    }

    /// Parsing never panics, whatever the input: it returns Ok or Err.
    #[test]
    fn parsing_never_panics(s in "\\PC{0,20}") {
        let _ = s.parse::<Version>();
        let _ = s.parse::<VersionReq>();
    }
}
