//! cargo run -p kv-core --example json_roundtrip --features json
use kv_core::prelude::*;

fn main() -> Result<(), Error> {
    let mut store = Store::new();
    store.set("lang", "rust");
    store.set("tab", "a\tb");
    let json = store.to_json();
    println!("{json}");
    assert_eq!(Store::from_json(&json)?, store);
    Ok(())
}
