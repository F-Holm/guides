//! Conditions such as `status>=500`. `FromStr` is all that clap needs to
//! use the type in an argument.

use std::cmp::Ordering;
use std::str::FromStr;

use serde_json::Value;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Op {
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Filter {
    pub key: String,
    pub op: Op,
    pub value: String,
}

impl FromStr for Filter {
    type Err = String;

    fn from_str(s: &str) -> Result<Filter, String> {
        let at = s
            .find(['=', '!', '<', '>'])
            .ok_or("expected KEY=VALUE, or one of != < <= > >=")?;
        let (key, rest) = s.split_at(at);
        // Two-character operators first, or `<=` would be read as `<`.
        let operators = [
            ("!=", Op::Ne),
            ("<=", Op::Le),
            (">=", Op::Ge),
            ("=", Op::Eq),
            ("<", Op::Lt),
            (">", Op::Gt),
        ];
        let (op, value) = operators
            .into_iter()
            .find_map(|(text, op)| Some((op, rest.strip_prefix(text)?)))
            .ok_or("expected = after !")?;
        if key.is_empty() {
            return Err("the key is empty".into());
        }
        Ok(Filter {
            key: key.into(),
            op,
            value: value.into(),
        })
    }
}

/// `user.name` inside nested objects. A field whose own name has dots wins.
pub fn lookup<'a>(object: &'a Value, path: &str) -> Option<&'a Value> {
    object.get(path).or_else(|| {
        path.split('.')
            .try_fold(object, |value, key| value.get(key))
    })
}

/// A value as a person would write it: strings without quotes.
pub fn plain(value: &Value) -> String {
    match value {
        Value::String(s) => s.clone(),
        other => other.to_string(),
    }
}

impl Filter {
    /// Compares as numbers if both sides are numbers, and as text if not.
    /// A missing field only matches `!=`.
    pub fn matches(&self, object: &Value) -> bool {
        let Some(actual) = lookup(object, &self.key) else {
            return self.op == Op::Ne;
        };
        let ordering = match (actual.as_f64(), self.value.parse::<f64>()) {
            (Some(a), Ok(b)) => a.partial_cmp(&b),
            _ => Some(plain(actual).as_str().cmp(&self.value)),
        };
        match self.op {
            Op::Eq => ordering == Some(Ordering::Equal),
            Op::Ne => ordering != Some(Ordering::Equal),
            Op::Lt => ordering == Some(Ordering::Less),
            Op::Le => matches!(ordering, Some(Ordering::Less | Ordering::Equal)),
            Op::Gt => ordering == Some(Ordering::Greater),
            Op::Ge => matches!(ordering, Some(Ordering::Greater | Ordering::Equal)),
        }
    }
}

#[cfg(test)]
mod tests {
    use serde_json::json;

    use super::*;

    #[test]
    fn parsing() {
        let f: Filter = "status>=500".parse().unwrap();
        assert_eq!(
            f,
            Filter {
                key: "status".into(),
                op: Op::Ge,
                value: "500".into()
            }
        );
        // Only the first operator counts.
        assert_eq!("url=/a?b=c".parse::<Filter>().unwrap().value, "/a?b=c");
        assert_eq!("msg=".parse::<Filter>().unwrap().value, "");
        assert!("level".parse::<Filter>().is_err());
        assert!("a!b".parse::<Filter>().is_err());
        assert_eq!("=x".parse::<Filter>(), Err("the key is empty".into()));
    }

    #[test]
    fn matching() {
        let v = json!({"status": 500, "ms": 9.5, "user": {"name": "ana"}, "ok": true, "a.b": 1});
        for yes in [
            "status=500",
            "status=500.0",
            "status>99",
            "ms<10",
            "user.name=ana",
            "ok=true",
            "a.b=1",
            "nope!=1",
        ] {
            assert!(yes.parse::<Filter>().unwrap().matches(&v), "{yes}");
        }
        for no in [
            "status!=500",
            "status<=99",
            "user.name=bob",
            "nope=1",
            "user.name.x=1",
            "nope<1",
        ] {
            assert!(!no.parse::<Filter>().unwrap().matches(&v), "{no}");
        }
    }
}
