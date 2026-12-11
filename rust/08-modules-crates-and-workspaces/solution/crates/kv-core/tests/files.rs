//! Integration tests see only the public API, like any other user.
use kv_core::{Error, Store, codec::DecodeError};

fn temp(name: &str) -> std::path::PathBuf {
    std::env::temp_dir().join(format!("kv-core-{name}-{}", std::process::id()))
}

#[test]
fn save_and_load() {
    let path = temp("roundtrip");
    let mut store = Store::new();
    store.set("k1", "v1");
    store.set("multi\nline", "tab\tvalue");
    store.save(&path).unwrap();
    assert_eq!(Store::load(&path).unwrap(), store);
    assert!(!path.with_extension("tmp").exists());
    std::fs::remove_file(&path).unwrap();
    assert!(Store::load(&path).unwrap().is_empty()); // missing file: empty store
}

#[test]
fn decode_errors_have_lines() {
    let path = temp("bad");
    std::fs::write(&path, "a\t1\nbroken\n").unwrap();
    match Store::load(&path) {
        Err(Error::Decode {
            line: 2,
            source: DecodeError::MissingTab,
        }) => {}
        other => panic!("{other:?}"),
    }
    std::fs::remove_file(&path).unwrap();
}

#[cfg(feature = "json")]
#[test]
fn json() {
    let store = Store::from_json(r#"{"b": "2", "a": "1"}"#).unwrap();
    assert_eq!(store.iter().collect::<Vec<_>>(), [("a", "1"), ("b", "2")]);
    assert!(matches!(Store::from_json("[1]"), Err(Error::Json(_))));
}
