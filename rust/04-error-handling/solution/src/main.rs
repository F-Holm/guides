//! `confget FILE [KEY [TYPE]]`: prints a configuration value, checked as TYPE
//! (str, int, uint, float, bool). Without KEY, prints every key and value.
//!
//! The library returns typed errors; this binary only reports them, so it
//! uses anyhow: one error type for everything, plus context on the way up.
use std::process::ExitCode;

use anyhow::{Context, Result, bail};
use settings::Config;

fn run(args: &[String]) -> Result<()> {
    let (file, key, kind) = match args {
        [file] => (file, None, "str"),
        [file, key] => (file, Some(key), "str"),
        [file, key, kind] => (file, Some(key), kind.as_str()),
        _ => bail!("usage: confget FILE [KEY [str|int|uint|float|bool]]"),
    };
    let config =
        Config::load(file).with_context(|| format!("loading configuration from {file}"))?;
    let Some(key) = key else {
        for k in config.keys() {
            println!("{k} = {}", config.get_str(k).unwrap_or_default());
        }
        return Ok(());
    };
    let value = match kind {
        "str" => config.get::<String>(key)?,
        "int" => config.get::<i64>(key)?.to_string(),
        "uint" => config.get::<u64>(key)?.to_string(),
        "float" => config.get::<f64>(key)?.to_string(),
        "bool" => config.get::<bool>(key)?.to_string(),
        other => bail!("unknown type `{other}` (str, int, uint, float, bool)"),
    };
    println!("{value}");
    Ok(())
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            // {:#} prints the whole chain on one line: "outer: inner: root cause".
            eprintln!("confget: {e:#}");
            ExitCode::FAILURE
        }
    }
}
