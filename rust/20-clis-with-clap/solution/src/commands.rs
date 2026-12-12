//! The subcommands. They write to any `Write`, so tests can read the result.

use std::collections::HashMap;
use std::io::Write;

use anstyle::{AnsiColor, Style};
use anyhow::Result;
use serde_json::{Map, Value};

use crate::cli::{Count, Global, Grep, Output};
use crate::filter::{lookup, plain};
use crate::input::for_each_match;

const KEY: Style = AnsiColor::Cyan.on_default();

/// Returns how many lines matched.
pub fn grep(args: &Grep, global: &Global, out: &mut impl Write) -> Result<u64> {
    let mut matches = 0;
    for_each_match(&args.selection, global, |value| {
        matches += 1;
        let value = if args.fields.is_empty() {
            value
        } else {
            project(&value, &args.fields)
        };
        print(&value, args.output, out)?;
        Ok(args.limit != Some(matches))
    })?;
    Ok(matches)
}

/// The requested fields, in the requested order. Missing ones are null.
fn project(value: &Value, fields: &[String]) -> Value {
    let pair = |field: &String| {
        (
            field.clone(),
            lookup(value, field).cloned().unwrap_or(Value::Null),
        )
    };
    Value::Object(fields.iter().map(pair).collect::<Map<_, _>>())
}

fn print(value: &Value, output: Output, out: &mut impl Write) -> Result<()> {
    let object = value.as_object().expect("only objects reach this point");
    match output {
        Output::Json => writeln!(out, "{value}")?,
        Output::Logfmt => {
            for (i, (key, value)) in object.iter().enumerate() {
                let space = if i == 0 { "" } else { " " };
                let mut text = plain(value);
                if text.is_empty() || text.contains([' ', '"', '=', '\n', '\t']) {
                    text = Value::String(text).to_string();
                }
                write!(out, "{space}{KEY}{key}{KEY:#}={text}")?;
            }
            writeln!(out)?;
        }
        Output::Tsv => {
            let cells: Vec<String> = object
                .values()
                .map(|v| plain(v).replace(['\t', '\n'], " "))
                .collect();
            writeln!(out, "{}", cells.join("\t"))?;
        }
    }
    Ok(())
}

pub fn count(args: &Count, global: &Global, out: &mut impl Write) -> Result<u64> {
    let mut groups: HashMap<String, u64> = HashMap::new();
    let mut matches = 0;
    for_each_match(&args.selection, global, |value| {
        matches += 1;
        *groups
            .entry(lookup(&value, &args.by).map_or("-".into(), plain))
            .or_default() += 1;
        Ok(true)
    })?;
    let mut groups: Vec<_> = groups.into_iter().collect();
    // Most frequent first; equal counts by name, so the order is fixed.
    groups.sort_by(|a, b| b.1.cmp(&a.1).then_with(|| a.0.cmp(&b.0)));
    for (value, n) in groups.into_iter().take(args.top.unwrap_or(usize::MAX)) {
        writeln!(out, "{n:>7}  {KEY}{value}{KEY:#}")?;
    }
    Ok(matches)
}
