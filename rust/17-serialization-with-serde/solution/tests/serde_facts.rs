//! Small experiments: how serde maps Rust to data. The theory quotes them.
use std::borrow::Cow;
use std::collections::BTreeMap;

use serde::{Deserialize, Serialize};
use serde_json::{Value, json};

#[derive(Debug, PartialEq, Serialize, Deserialize)]
enum External {
    Unit,
    Newtype(u8),
    Struct { x: u8 },
}

#[derive(Debug, PartialEq, Serialize, Deserialize)]
#[serde(tag = "t")]
enum Internal {
    Unit,
    Struct { x: u8 },
}

#[derive(Debug, PartialEq, Serialize, Deserialize)]
#[serde(tag = "t", content = "c")]
enum Adjacent {
    Unit,
    Newtype(u8),
    Struct { x: u8 },
}

#[derive(Debug, PartialEq, Serialize, Deserialize)]
#[serde(untagged)]
enum Untagged {
    Number(u8),
    Text(String),
}

fn j<T: Serialize>(value: &T) -> Value {
    serde_json::to_value(value).unwrap()
}

#[test]
fn the_four_enum_representations() {
    assert_eq!(j(&External::Unit), json!("Unit"));
    assert_eq!(j(&External::Newtype(1)), json!({"Newtype": 1}));
    assert_eq!(j(&External::Struct { x: 1 }), json!({"Struct": {"x": 1}}));
    assert_eq!(j(&Internal::Unit), json!({"t": "Unit"}));
    assert_eq!(
        j(&Internal::Struct { x: 1 }),
        json!({"t": "Struct", "x": 1})
    );
    assert_eq!(j(&Adjacent::Unit), json!({"t": "Unit"}));
    assert_eq!(j(&Adjacent::Newtype(1)), json!({"t": "Newtype", "c": 1}));
    assert_eq!(
        j(&Adjacent::Struct { x: 1 }),
        json!({"t": "Struct", "c": {"x": 1}})
    );
    assert_eq!(j(&Untagged::Number(1)), json!(1));
    assert_eq!(j(&Untagged::Text("a".into())), json!("a"));
}

#[test]
fn untagged_errors_are_vague() {
    let e = serde_json::from_str::<Untagged>("300").unwrap_err();
    assert_eq!(
        e.to_string(),
        "data did not match any variant of untagged enum Untagged"
    );
    let e = serde_json::from_str::<External>(r#"{"Newtype": 300}"#).unwrap_err();
    assert_eq!(
        e.to_string(),
        "invalid value: integer `300`, expected u8 at line 1 column 15"
    );
}

#[derive(Deserialize)]
struct Borrowed<'a> {
    plain: &'a str,
    #[serde(borrow)]
    maybe: Cow<'a, str>,
}

#[test]
fn strings_can_be_borrowed_from_the_input() {
    let text = r#"{"plain": "abc", "maybe": "abc"}"#.to_string();
    let b: Borrowed = serde_json::from_str(&text).unwrap();
    assert!(
        text.as_bytes().as_ptr_range().contains(&b.plain.as_ptr()),
        "points into `text`"
    );
    assert!(matches!(b.maybe, Cow::Borrowed(_)));

    // An escape must be decoded, so there is nothing to borrow.
    let text = r#"{"plain": "abc", "maybe": "a\nc"}"#;
    assert!(matches!(
        serde_json::from_str::<Borrowed>(text).unwrap().maybe,
        Cow::Owned(_)
    ));
    let e = serde_json::from_str::<Borrowed>(r#"{"plain": "a\nc", "maybe": ""}"#)
        .err()
        .unwrap();
    assert_eq!(
        e.to_string(),
        "invalid type: string \"a\\nc\", expected a borrowed string at line 1 column 16"
    );
}

#[derive(Debug, PartialEq, Serialize, Deserialize)]
struct Extra {
    id: u32,
    #[serde(flatten)]
    rest: BTreeMap<String, Value>,
}

#[test]
fn flatten_keeps_unknown_fields() {
    let text = r#"{"id":1,"color":"red","size":[1,2]}"#;
    let e: Extra = serde_json::from_str(text).unwrap();
    assert_eq!(e.rest["color"], "red");
    assert_eq!(serde_json::to_string(&e).unwrap(), text);
}

#[derive(Debug, PartialEq, Serialize, Deserialize)]
struct Reading {
    sensor: String,
    celsius: f32,
    ok: bool,
}

#[test]
fn binary_formats_are_smaller_but_not_self_describing() {
    let r = Reading {
        sensor: "roof".into(),
        celsius: 21.5,
        ok: true,
    };
    assert_eq!(serde_json::to_string(&r).unwrap().len(), 42);
    let bytes = postcard::to_stdvec(&r).unwrap();
    assert_eq!(bytes, [4, b'r', b'o', b'o', b'f', 0, 0, 0xac, 0x41, 1]);
    assert_eq!(postcard::from_bytes::<Reading>(&bytes).unwrap(), r);

    // An internally tagged enum must look for its tag before it knows the
    // variant, which needs `deserialize_any`: postcard has no type
    // information to answer with.
    let bytes = postcard::to_stdvec(&Internal::Struct { x: 1 }).unwrap();
    assert_eq!(
        postcard::from_bytes::<Internal>(&bytes),
        Err(postcard::Error::WontImplement)
    );
    let bytes = postcard::to_stdvec(&External::Struct { x: 1 }).unwrap();
    assert_eq!(
        postcard::from_bytes::<External>(&bytes),
        Ok(External::Struct { x: 1 })
    );
}

#[test]
fn json_pitfalls() {
    // JSON has no NaN: it silently becomes null, which f64 cannot read.
    assert_eq!(serde_json::to_string(&f64::NAN).unwrap(), "null");
    assert!(serde_json::from_str::<f64>("null").is_err());
    // Map keys must be strings (or numbers, which are quoted).
    assert_eq!(
        serde_json::to_string(&BTreeMap::from([(1, 2)])).unwrap(),
        r#"{"1":2}"#
    );
    let e = serde_json::to_string(&BTreeMap::from([((1, 2), 3)])).unwrap_err();
    assert_eq!(e.to_string(), "key must be a string");
    // A missing Option field is None, with no attribute.
    #[derive(Deserialize)]
    struct O {
        a: Option<u8>,
    }
    assert_eq!(serde_json::from_str::<O>("{}").unwrap().a, None);
}
