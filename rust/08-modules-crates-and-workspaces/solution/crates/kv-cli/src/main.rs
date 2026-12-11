//! `kv FILE COMMAND`: reads and changes a kv-core store file.
//!
//! ```text
//! kv data.kv set KEY VALUE      kv data.kv get KEY      kv data.kv del KEY
//! kv data.kv list [PREFIX]      kv data.kv export       kv data.kv import < x.json
//! ```
#[cfg(feature = "json")] // used only by `import`
use std::io::Read;
use std::process::ExitCode;

use kv_core::Store;

const USAGE: &str =
    "usage: kv FILE (get KEY | set KEY VALUE | del KEY | list [PREFIX] | export | import)";

fn run(args: &[String]) -> Result<(), String> {
    let [file, command, rest @ ..] = args else {
        return Err(USAGE.into());
    };
    // Show the error and its source: "data.kv: line 2: expected key<TAB>value".
    let fail = |e: kv_core::Error| {
        let source = std::error::Error::source(&e)
            .map(|s| format!(": {s}"))
            .unwrap_or_default();
        format!("{file}: {e}{source}")
    };
    let mut store = Store::load(file).map_err(fail)?;
    match (command.as_str(), rest) {
        ("get", [key]) => match store.get(key) {
            Some(value) => println!("{value}"),
            None => return Err(format!("{key}: not found")),
        },
        ("set", [key, value]) => {
            store.set(key.as_str(), value.as_str());
            store.save(file).map_err(fail)?;
        }
        ("del", [key]) => {
            store.remove(key).ok_or(format!("{key}: not found"))?;
            store.save(file).map_err(fail)?;
        }
        ("list", [] | [_]) => {
            let prefix = rest.first().map_or("", String::as_str);
            for (k, v) in store.with_prefix(prefix) {
                println!("{k}\t{v}");
            }
        }
        // Without the json feature these commands do not exist at all.
        #[cfg(feature = "json")]
        ("export", []) => println!("{}", store.to_json()),
        #[cfg(feature = "json")]
        ("import", []) => {
            let mut text = String::new();
            std::io::stdin()
                .read_to_string(&mut text)
                .map_err(|e| format!("stdin: {e}"))?;
            Store::from_json(&text)
                .map_err(fail)?
                .save(file)
                .map_err(fail)?;
        }
        #[cfg(not(feature = "json"))]
        ("export" | "import", []) => return Err("built without the `json` feature".into()),
        _ => return Err(USAGE.into()),
    }
    Ok(())
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("kv: {e}");
            ExitCode::FAILURE
        }
    }
}
