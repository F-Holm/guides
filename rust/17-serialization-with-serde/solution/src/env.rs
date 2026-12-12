//! A data format of our own: any `Serialize` value as `NAME=value` lines,
//! with nested names joined by `_`.
//!
//! ```
//! #[derive(serde::Serialize)]
//! struct Db { host: String, ports: Vec<u16> }
//!
//! let db = Db { host: "my db".into(), ports: vec![1, 2] };
//! assert_eq!(
//!     confconv::env::to_string(&db, "DB").unwrap(),
//!     "DB_HOST='my db'\nDB_PORTS_0=1\nDB_PORTS_1=2\n",
//! );
//! ```

use std::fmt::{self, Display};

use serde::ser::{self, Impossible, Serialize};

#[derive(Debug, PartialEq, Eq)]
pub struct Error(String);

impl Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for Error {}

// What `S::Error::custom("...")` calls inside Serialize implementations.
impl ser::Error for Error {
    fn custom<T: Display>(msg: T) -> Self {
        Error(msg.to_string())
    }
}

/// Serializes `value`; every name starts with `prefix`.
pub fn to_string<T: Serialize + ?Sized>(value: &T, prefix: &str) -> Result<String, Error> {
    let mut out = String::new();
    value.serialize(Serializer {
        out: &mut out,
        name: prefix.to_string(),
    })?;
    Ok(out)
}

/// Serializes one value under one name. Containers create one of these for
/// each of their elements, with a longer name.
struct Serializer<'a> {
    out: &'a mut String,
    name: String,
}

impl Serializer<'_> {
    fn line(self, value: &str) -> Result<(), Error> {
        self.out.push_str(&self.name);
        self.out.push('=');
        self.out.push_str(&quote(value));
        self.out.push('\n');
        Ok(())
    }
}

/// Quotes for a POSIX shell: 'it'\''s'.
fn quote(s: &str) -> String {
    let safe = |b: u8| b.is_ascii_alphanumeric() || b"_-./:,@%+=".contains(&b);
    if s.bytes().all(safe) {
        s.to_string()
    } else {
        format!("'{}'", s.replace('\'', r"'\''"))
    }
}

/// A field or map key as part of a variable name: "log-level" -> LOG_LEVEL.
fn name_part(key: &str) -> Result<String, Error> {
    if key.is_empty()
        || !key
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || b == b'_' || b == b'-')
    {
        return Err(Error(format!("cannot use {key:?} in a variable name")));
    }
    Ok(key.replace('-', "_").to_ascii_uppercase())
}

/// Implements methods that write a scalar with its `Display`.
macro_rules! scalars {
    ($($method:ident: $ty:ty),* $(,)?) => {
        $(fn $method(self, v: $ty) -> Result<(), Error> { self.line(&v.to_string()) })*
    };
}

impl<'a> ser::Serializer for Serializer<'a> {
    type Ok = ();
    type Error = Error;
    type SerializeSeq = Seq<'a>;
    type SerializeTuple = Seq<'a>;
    type SerializeTupleStruct = Seq<'a>;
    type SerializeMap = Map<'a>;
    type SerializeStruct = Map<'a>;
    // `Impossible` is the type for a compound we refuse to serialize.
    type SerializeTupleVariant = Impossible<(), Error>;
    type SerializeStructVariant = Impossible<(), Error>;

    scalars! {
        serialize_bool: bool,
        serialize_i8: i8, serialize_i16: i16, serialize_i32: i32, serialize_i64: i64,
        serialize_u8: u8, serialize_u16: u16, serialize_u32: u32, serialize_u64: u64,
        serialize_f32: f32, serialize_f64: f64,
        serialize_char: char,
        serialize_str: &str,
    }

    fn serialize_bytes(self, _: &[u8]) -> Result<(), Error> {
        Err(Error(format!("{}: bytes are not supported", self.name)))
    }

    /// `None` writes no line: the variable stays unset.
    fn serialize_none(self) -> Result<(), Error> {
        Ok(())
    }

    fn serialize_some<T: Serialize + ?Sized>(self, value: &T) -> Result<(), Error> {
        value.serialize(self)
    }

    fn serialize_unit(self) -> Result<(), Error> {
        Ok(())
    }

    fn serialize_unit_struct(self, _: &'static str) -> Result<(), Error> {
        Ok(())
    }

    fn serialize_unit_variant(
        self,
        _: &'static str,
        _: u32,
        variant: &'static str,
    ) -> Result<(), Error> {
        self.line(variant)
    }

    fn serialize_newtype_struct<T: Serialize + ?Sized>(
        self,
        _: &'static str,
        value: &T,
    ) -> Result<(), Error> {
        value.serialize(self)
    }

    fn serialize_newtype_variant<T: Serialize + ?Sized>(
        self,
        _: &'static str,
        _: u32,
        variant: &'static str,
        value: &T,
    ) -> Result<(), Error> {
        let name = format!("{}_{}", self.name, name_part(variant)?);
        value.serialize(Serializer {
            out: self.out,
            name,
        })
    }

    fn serialize_seq(self, _: Option<usize>) -> Result<Seq<'a>, Error> {
        Ok(Seq {
            out: self.out,
            name: self.name,
            index: 0,
        })
    }

    fn serialize_tuple(self, len: usize) -> Result<Seq<'a>, Error> {
        self.serialize_seq(Some(len))
    }

    fn serialize_tuple_struct(self, _: &'static str, len: usize) -> Result<Seq<'a>, Error> {
        self.serialize_seq(Some(len))
    }

    fn serialize_map(self, _: Option<usize>) -> Result<Map<'a>, Error> {
        Ok(Map {
            out: self.out,
            name: self.name,
            key: None,
        })
    }

    fn serialize_struct(self, _: &'static str, len: usize) -> Result<Map<'a>, Error> {
        self.serialize_map(Some(len))
    }

    fn serialize_tuple_variant(
        self,
        _: &'static str,
        _: u32,
        variant: &'static str,
        _: usize,
    ) -> Result<Self::SerializeTupleVariant, Error> {
        Err(Error(format!(
            "{}: the variant {variant} is not supported",
            self.name
        )))
    }

    fn serialize_struct_variant(
        self,
        _: &'static str,
        _: u32,
        variant: &'static str,
        _: usize,
    ) -> Result<Self::SerializeStructVariant, Error> {
        Err(Error(format!(
            "{}: the variant {variant} is not supported",
            self.name
        )))
    }
}

/// A sequence in progress: elements are named NAME_0, NAME_1...
struct Seq<'a> {
    out: &'a mut String,
    name: String,
    index: usize,
}

impl Seq<'_> {
    fn element<T: Serialize + ?Sized>(&mut self, value: &T) -> Result<(), Error> {
        let name = format!("{}_{}", self.name, self.index);
        self.index += 1;
        value.serialize(Serializer {
            out: self.out,
            name,
        })
    }
}

impl ser::SerializeSeq for Seq<'_> {
    type Ok = ();
    type Error = Error;
    fn serialize_element<T: Serialize + ?Sized>(&mut self, value: &T) -> Result<(), Error> {
        self.element(value)
    }
    fn end(self) -> Result<(), Error> {
        Ok(())
    }
}

impl ser::SerializeTuple for Seq<'_> {
    type Ok = ();
    type Error = Error;
    fn serialize_element<T: Serialize + ?Sized>(&mut self, value: &T) -> Result<(), Error> {
        self.element(value)
    }
    fn end(self) -> Result<(), Error> {
        Ok(())
    }
}

impl ser::SerializeTupleStruct for Seq<'_> {
    type Ok = ();
    type Error = Error;
    fn serialize_field<T: Serialize + ?Sized>(&mut self, value: &T) -> Result<(), Error> {
        self.element(value)
    }
    fn end(self) -> Result<(), Error> {
        Ok(())
    }
}

/// A map or struct in progress: elements are named NAME_KEY.
struct Map<'a> {
    out: &'a mut String,
    name: String,
    /// The key waiting for its value (maps only).
    key: Option<String>,
}

impl Map<'_> {
    fn entry<T: Serialize + ?Sized>(&mut self, key: &str, value: &T) -> Result<(), Error> {
        let name = format!("{}_{}", self.name, name_part(key)?);
        value.serialize(Serializer {
            out: self.out,
            name,
        })
    }
}

impl ser::SerializeStruct for Map<'_> {
    type Ok = ();
    type Error = Error;
    fn serialize_field<T: Serialize + ?Sized>(
        &mut self,
        key: &'static str,
        value: &T,
    ) -> Result<(), Error> {
        self.entry(key, value)
    }
    fn end(self) -> Result<(), Error> {
        Ok(())
    }
}

impl ser::SerializeMap for Map<'_> {
    type Ok = ();
    type Error = Error;
    fn serialize_key<T: Serialize + ?Sized>(&mut self, key: &T) -> Result<(), Error> {
        // A key can be any Serialize type. serde_json's Value gives us its
        // text without a second serializer just for keys.
        self.key = match serde_json::to_value(key).map_err(ser::Error::custom)? {
            serde_json::Value::String(s) => Some(s),
            serde_json::Value::Number(n) => Some(n.to_string()),
            other => return Err(Error(format!("{}: unsupported key {other}", self.name))),
        };
        Ok(())
    }
    fn serialize_value<T: Serialize + ?Sized>(&mut self, value: &T) -> Result<(), Error> {
        let key = self
            .key
            .take()
            .expect("serialize_value called before serialize_key");
        self.entry(&key, value)
    }
    fn end(self) -> Result<(), Error> {
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use std::collections::BTreeMap;

    use super::*;

    #[derive(serde::Serialize)]
    enum Level {
        Debug,
        Custom(u8),
        Range { from: u8 },
    }

    #[test]
    fn scalars_options_and_variants() {
        assert_eq!(to_string(&3.5, "X").unwrap(), "X=3.5\n");
        assert_eq!(to_string(&Some(true), "X").unwrap(), "X=true\n");
        assert_eq!(to_string(&None::<bool>, "X").unwrap(), "");
        assert_eq!(to_string(&(1, 'a'), "X").unwrap(), "X_0=1\nX_1=a\n");
        assert_eq!(to_string(&Level::Debug, "X").unwrap(), "X=Debug\n");
        assert_eq!(to_string(&Level::Custom(7), "X").unwrap(), "X_CUSTOM=7\n");
        let e = to_string(&Level::Range { from: 1 }, "X").unwrap_err();
        assert_eq!(e.to_string(), "X: the variant Range is not supported");
    }

    #[test]
    fn values_are_quoted_for_the_shell() {
        assert_eq!(
            to_string("it's $HOME", "X").unwrap(),
            "X='it'\\''s $HOME'\n"
        );
        assert_eq!(to_string("", "X").unwrap(), "X=\n");
    }

    #[test]
    fn map_keys_become_names() {
        assert_eq!(
            to_string(&BTreeMap::from([("log-level", 1)]), "X").unwrap(),
            "X_LOG_LEVEL=1\n"
        );
        assert_eq!(
            to_string(&BTreeMap::from([(80, "web")]), "X").unwrap(),
            "X_80=web\n"
        );
        let e = to_string(&BTreeMap::from([("a=b; rm", 1)]), "X").unwrap_err();
        assert_eq!(e.to_string(), "cannot use \"a=b; rm\" in a variable name");
    }
}
