//! A tiny template engine that never copies the template: every piece of a
//! parsed [`Template`] is a slice of the source text, and the borrow checker
//! makes sure the source outlives it.
//!
//! ```
//! use std::collections::HashMap;
//! let t = tmpl::Template::parse("Hello, {{ name | upper }}!").unwrap();
//! let vars = HashMap::from([("name", "ada")]);
//! assert_eq!(t.render(&vars).unwrap(), "Hello, ADA!");
//! ```

use std::borrow::Cow;
use std::collections::HashMap;
use std::fmt;

/// One part of a template. `'a` is the lifetime of the source text: a Piece
/// cannot outlive the string it points into.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Piece<'a> {
    Text(&'a str),
    Var { name: &'a str, filters: Filters<'a> },
}

/// The filters after a variable (`{{ x | upper | raw }}`), still unparsed: a
/// slice of the source, split on demand. Copy, because it is just a `&str`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Filters<'a>(&'a str);

impl<'a> Filters<'a> {
    /// An iterator borrowing from the source (`'a`), not from `self`: it may
    /// outlive this `Filters` value.
    pub fn iter(&self) -> impl Iterator<Item = &'a str> + use<'a> {
        self.0.split('|').map(str::trim).filter(|f| !f.is_empty())
    }
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Template<'a> {
    source: &'a str,
    pieces: Vec<Piece<'a>>,
}

/// Errors point into the template too: no allocation to report them.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Error<'a> {
    Unclosed { offset: usize },
    EmptyTag { offset: usize },
    MissingVar(&'a str),
    UnknownFilter(&'a str),
}

impl fmt::Display for Error<'_> {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Error::Unclosed { offset } => write!(f, "unclosed {{{{ at byte {offset}"),
            Error::EmptyTag { offset } => write!(f, "empty {{{{ }}}} at byte {offset}"),
            Error::MissingVar(name) => write!(f, "no value for `{name}`"),
            Error::UnknownFilter(name) => {
                write!(f, "unknown filter `{name}` (upper, lower, trim, raw)")
            }
        }
    }
}

impl std::error::Error for Error<'_> {}

impl<'a> Template<'a> {
    /// The returned template borrows `source`: it lives at most as long.
    pub fn parse(source: &'a str) -> Result<Template<'a>, Error<'a>> {
        let mut pieces = Vec::new();
        let mut rest = source;
        while let Some(start) = rest.find("{{") {
            if start > 0 {
                pieces.push(Piece::Text(&rest[..start]));
            }
            let offset = source.len() - rest.len() + start;
            let after = &rest[start + 2..];
            let end = after.find("}}").ok_or(Error::Unclosed { offset })?;
            let tag = after[..end].trim();
            rest = &after[end + 2..];
            if tag.starts_with('!') {
                continue; // {{! a comment }}
            }
            let (name, filters) = split_once_trim(tag, '|');
            if name.is_empty() {
                return Err(Error::EmptyTag { offset });
            }
            let filters = Filters(filters);
            if let Some(bad) = filters
                .iter()
                .find(|f| !matches!(*f, "upper" | "lower" | "trim" | "raw"))
            {
                return Err(Error::UnknownFilter(bad));
            }
            pieces.push(Piece::Var { name, filters });
        }
        if !rest.is_empty() {
            pieces.push(Piece::Text(rest));
        }
        Ok(Template { source, pieces })
    }

    pub fn source(&self) -> &'a str {
        self.source
    }

    pub fn pieces(&self) -> &[Piece<'a>] {
        &self.pieces
    }

    /// The variable names, in order of first use. They borrow from the
    /// source, not from the template: they stay valid after it is dropped.
    pub fn variables(&self) -> Vec<&'a str> {
        let mut names: Vec<&'a str> = Vec::new();
        for piece in &self.pieces {
            if let Piece::Var { name, .. } = piece
                && !names.contains(name)
            {
                names.push(name);
            }
        }
        names
    }

    /// Renders with `vars`. Two different lifetimes meet here: the template's
    /// (`'a`) and the values' (anonymous). A missing variable is reported
    /// with a slice of the template, so the error has lifetime `'a`.
    pub fn render(&self, vars: &HashMap<&str, &str>) -> Result<String, Error<'a>> {
        let mut out = String::with_capacity(self.source.len());
        for piece in &self.pieces {
            match *piece {
                Piece::Text(text) => out.push_str(text),
                Piece::Var { name, filters } => {
                    let value = vars.get(name).ok_or(Error::MissingVar(name))?;
                    out.push_str(&apply(value, filters));
                }
            }
        }
        Ok(out)
    }
}

/// Applies the filters, then HTML-escapes unless `raw`. Returns a `Cow`:
/// borrowed when nothing had to change (no allocation), owned otherwise.
pub fn apply<'v>(value: &'v str, filters: Filters<'_>) -> Cow<'v, str> {
    let mut text: Cow<'v, str> = Cow::Borrowed(value);
    let mut raw = false;
    for f in filters.iter() {
        text = match f {
            "upper" => Cow::Owned(text.to_uppercase()),
            "lower" => Cow::Owned(text.to_lowercase()),
            // trim can stay borrowed: a shorter slice of the same text.
            "trim" => match text {
                Cow::Borrowed(s) => Cow::Borrowed(s.trim()),
                Cow::Owned(s) => Cow::Owned(s.trim().to_string()),
            },
            _ => {
                raw = true;
                text
            }
        };
    }
    if raw {
        return text;
    }
    match escape_html(&text) {
        Cow::Borrowed(_) => text, // nothing to escape: keep what we had
        Cow::Owned(escaped) => Cow::Owned(escaped),
    }
}

/// Escapes `& < > " '`. Allocates only if there is something to escape.
pub fn escape_html(s: &str) -> Cow<'_, str> {
    if !s.contains(['&', '<', '>', '"', '\'']) {
        return Cow::Borrowed(s);
    }
    let mut out = String::with_capacity(s.len() + 16);
    for c in s.chars() {
        match c {
            '&' => out.push_str("&amp;"),
            '<' => out.push_str("&lt;"),
            '>' => out.push_str("&gt;"),
            '"' => out.push_str("&quot;"),
            '\'' => out.push_str("&#39;"),
            c => out.push(c),
        }
    }
    Cow::Owned(out)
}

/// Both halves borrow from `s`. With one reference in and references out,
/// the lifetimes need no annotation (elision).
pub fn split_once_trim(s: &str, sep: char) -> (&str, &str) {
    match s.split_once(sep) {
        Some((a, b)) => (a.trim(), b.trim()),
        None => (s.trim(), ""),
    }
}

/// Two references in, one out: the compiler cannot guess which input the
/// result borrows from, so `'a` says "from either: valid while both are".
pub fn longer<'a>(a: &'a str, b: &'a str) -> &'a str {
    if b.chars().count() > a.chars().count() {
        b
    } else {
        a
    }
}

/// Parses `key=value` arguments into a map that borrows from them. One
/// reference in, so every reference out borrows from it: the lifetimes can
/// be elided (`clippy::needless_lifetimes` asks for that).
pub fn parse_vars(args: &[String]) -> Result<HashMap<&str, &str>, &str> {
    args.iter()
        .map(|a| a.split_once('=').ok_or(a.as_str()))
        .collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pieces_point_into_the_source() {
        let source = String::from("Hi {{ name }}, {{! ignored }}bye");
        let t = Template::parse(&source).unwrap();
        assert_eq!(
            t.pieces(),
            [
                Piece::Text("Hi "),
                Piece::Var {
                    name: "name",
                    filters: Filters("")
                },
                Piece::Text(", "),
                Piece::Text("bye"),
            ]
        );
        let Piece::Var { name, .. } = t.pieces()[1] else {
            unreachable!()
        };
        let start = source.as_ptr() as usize;
        assert!((start..start + source.len()).contains(&(name.as_ptr() as usize)));
    }

    #[test]
    fn render_with_filters_and_escaping() {
        let t = Template::parse("<p>{{ who | trim | upper }} says {{ msg }} {{ msg | raw }}</p>")
            .unwrap();
        let vars = HashMap::from([("who", "  ada "), ("msg", "<b>hi</b> & bye")]);
        assert_eq!(
            t.render(&vars).unwrap(),
            "<p>ADA says &lt;b&gt;hi&lt;/b&gt; &amp; bye <b>hi</b> & bye</p>"
        );
    }

    #[test]
    fn errors_borrow_from_the_template() {
        assert_eq!(
            Template::parse("a {{ b"),
            Err(Error::Unclosed { offset: 2 })
        );
        assert_eq!(Template::parse("{{ }}"), Err(Error::EmptyTag { offset: 0 }));
        assert_eq!(
            Template::parse("{{ x | shout }}"),
            Err(Error::UnknownFilter("shout"))
        );
        let t = Template::parse("{{ a }}{{ b }}").unwrap();
        let vars = HashMap::from([("a", "1")]);
        assert_eq!(t.render(&vars), Err(Error::MissingVar("b")));
        assert_eq!(Error::MissingVar("b").to_string(), "no value for `b`");
    }

    #[test]
    fn variables_outlive_the_template() {
        let source = "{{ x }} {{ y }} {{ x | upper }}";
        let names = {
            let t = Template::parse(source).unwrap();
            t.variables()
        }; // t is dropped here; names borrow from `source`, which is still alive
        assert_eq!(names, ["x", "y"]);
    }

    #[test]
    fn cow_avoids_allocations() {
        assert!(matches!(escape_html("plain"), Cow::Borrowed("plain")));
        assert!(matches!(escape_html("a<b"), Cow::Owned(_)));
        assert!(matches!(apply("  x ", Filters("trim")), Cow::Borrowed("x")));
        assert!(matches!(apply("x", Filters("upper")), Cow::Owned(_)));
    }

    #[test]
    fn helpers() {
        assert_eq!(split_once_trim(" a | b ", '|'), ("a", "b"));
        assert_eq!(longer("abc", "de"), "abc");
        let args = vec!["a=1".to_string(), "b=x=y".to_string()];
        let vars = parse_vars(&args).unwrap();
        assert_eq!((vars["a"], vars["b"]), ("1", "x=y"));
        let bad = vec!["oops".to_string()];
        assert_eq!(parse_vars(&bad), Err("oops"));
    }
}
