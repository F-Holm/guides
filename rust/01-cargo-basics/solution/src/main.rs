//! convert <value> <from> <to>: prints the converted value.
use std::process::ExitCode;

use convert::{Unit, convert};

fn run(args: &[String]) -> Result<String, String> {
    let [value, from, to] = args else {
        return Err("usage: convert <value> <from> <to>   (units: m km mi ft C F K)".into());
    };
    let value: f64 = value
        .parse()
        .map_err(|_| format!("not a number: '{value}'"))?;
    let from: Unit = from.parse().map_err(|e| format!("{e}"))?;
    let to: Unit = to.parse().map_err(|e| format!("{e}"))?;
    let result = convert(value, from, to).map_err(|e| e.to_string())?;
    Ok(format!("{} {to}", round_significant(result, 6)))
}

/// Rounds to `digits` significant digits: 62.137119 -> 62.1371. Display then
/// prints the shortest form, without trailing zeros.
fn round_significant(x: f64, digits: i32) -> f64 {
    if x == 0.0 || !x.is_finite() {
        return x;
    }
    let magnitude = x.abs().log10().floor() as i32; // 62.1 -> 1, 0.05 -> -2
    let factor = 10f64.powi(digits - 1 - magnitude);
    (x * factor).round() / factor
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    match run(&args) {
        Ok(line) => {
            println!("{line}");
            ExitCode::SUCCESS
        }
        Err(message) => {
            eprintln!("convert: {message}");
            ExitCode::FAILURE
        }
    }
}
