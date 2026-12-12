# 17 · Serialization with serde

## Goals

- Understand serde's split between data structures and data formats.
- Derive `Serialize` and `Deserialize`, and shape the result with attributes.
- Choose a representation for enums.
- Write implementations by hand: `with` modules, `Visitor`, and a format of your own.
- Read errors, and know the limits of each format.

## The model

serde itself knows no format. It defines a **data model** of 29 types (bool, integers, strings, sequences, maps, structs, enum variants...) and two pairs of traits:

| | Data structure side | Format side |
|---|---|---|
| Writing | `Serialize`: "I am a struct with these fields" | `Serializer`: `serde_json`, `toml`, `postcard`... |
| Reading | `Deserialize`: "I expect a struct with these fields" | `Deserializer`: the same crates |

Any type works with any format, with no reflection and no intermediate tree. The compiler generates the code for each pair that the program uses.

```rust
#[derive(Serialize, Deserialize)]
struct Reading { sensor: String, celsius: f32, ok: bool }

let r: Reading = serde_json::from_str(r#"{"sensor": "roof", "celsius": 21.5, "ok": true}"#)?;
let toml = toml::to_string_pretty(&r)?;
let bytes = postcard::to_stdvec(&r)?;          // a compact binary format
```

`Cargo.toml` needs the feature: `serde = { version = "1", features = ["derive"] }`.

### `Value`, when the shape is unknown

`serde_json::Value` is an enum that holds any JSON document. `json!` builds one:

```rust
let v: Value = serde_json::from_str(text)?;
let port = v["server"]["port"].as_u64();       // a missing key gives Value::Null, not a panic
let body = json!({ "error": message, "code": 42 });
```

Prefer a typed struct whenever you know the shape: errors are found once, at the edge of the program.

## Attributes

```rust
#[derive(Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Config {
    pub name: String,
    #[serde(with = "crate::duration")]
    pub timeout: Duration,
    #[serde(default = "default_workers")]
    pub workers: u16,
    #[serde(default, skip_serializing_if = "BTreeMap::is_empty")]
    pub env: BTreeMap<String, String>,
    #[serde(default, rename = "service")]
    pub services: Vec<Service>,
}
```

| Attribute | Effect |
|-----------|--------|
| `rename = "x"`, `rename_all = "camelCase"` | the name in the data |
| `alias = "old"` | also accept this name when reading |
| `default`, `default = "function"` | the value when the field is missing |
| `skip`, `skip_serializing_if = "path"` | leave it out, always or conditionally |
| `deny_unknown_fields` | unknown fields are errors |
| `flatten` | merge an inner struct or map into this level |
| `with = "module"` | use `module::serialize` and `module::deserialize` for this field |
| `try_from = "T"`, `into = "T"` | go through another type, which is a good place to validate |

- A missing `Option<T>` field is `None`, with no attribute. Any other missing field is an error unless it has a `default`.
- `skip_serializing_if` needs a matching `default`, or the output cannot be read back.
- `flatten` with a map keeps unknown fields instead of losing them:

  ```rust
  struct Extra { id: u32, #[serde(flatten)] rest: BTreeMap<String, Value> }
  // {"id":1,"color":"red","size":[1,2]} survives a round trip
  ```

  It does not combine with `deny_unknown_fields`.

For configuration files, use `deny_unknown_fields`: a typo becomes an error instead of a silent default. For messages between programs, ignoring unknown fields (the default) lets a new sender talk to an old receiver.

## Enums: four representations

The same value, `Struct { x: 1 }`, in JSON:

| Attribute | `Struct { x: 1 }` | `Unit` | |
|-----------|-------------------|--------|--|
| none (external) | `{"Struct": {"x": 1}}` | `"Unit"` | works with every format |
| `tag = "t"` (internal) | `{"t": "Struct", "x": 1}` | `{"t": "Unit"}` | common in APIs; no tuple variants |
| `tag = "t", content = "c"` (adjacent) | `{"t": "Struct", "c": {"x": 1}}` | `{"t": "Unit"}` | supports tuple variants |
| `untagged` | `{"x": 1}` | `null` | tries each variant, in order |

`untagged` has vague errors, because serde only knows that nothing matched:

```
data did not match any variant of untagged enum Untagged
```

The external form gives the real reason: ``invalid value: integer `300`, expected u8 at line 1 column 15``.

## Implementations by hand

### `with`: one field, or a type you do not own

`Duration` is a foreign type, so the orphan rule stops you from implementing serde's traits for it. A module with two functions is enough:

```rust
pub fn serialize<S: Serializer>(d: &Duration, serializer: S) -> Result<S::Ok, S::Error> {
    serializer.serialize_str(&format(*d))             // "1m30s"
}
pub fn deserialize<'de, D: Deserializer<'de>>(deserializer: D) -> Result<Duration, D::Error> { ... }
```

### `Deserialize` and the visitor

Writing is direct: the type calls one method of the serializer. Reading is inverted. The type says what it hopes for, and the deserializer calls back the method of a `Visitor` that matches what it **found**:

```rust
impl<'de> Deserialize<'de> for Version {
    fn deserialize<D: Deserializer<'de>>(deserializer: D) -> Result<Version, D::Error> {
        struct VersionVisitor;
        impl Visitor<'_> for VersionVisitor {
            type Value = Version;
            fn expecting(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
                f.write_str("a version string like \"1.4.2\"")
            }
            fn visit_str<E: de::Error>(self, s: &str) -> Result<Version, E> {
                s.parse().map_err(E::custom)
            }
        }
        deserializer.deserialize_str(VersionVisitor)
    }
}
```

Every `visit_*` method that you do not write returns an error built from `expecting`. An unquoted version in the file gives:

```
invalid type: floating point `1.4`, expected a version string like "1.4.2" at line 3 column 16
```

To accept several types (a string **or** a number), implement several `visit_*` methods and call `deserialize_any`. JSON integers arrive at `visit_u64` (`visit_i64` if negative) and TOML integers at `visit_i64`, so write both.

If the type already has `FromStr` and `Display`, a shortcut without a visitor is `String::deserialize(d)?.parse().map_err(de::Error::custom)`. It allocates, and its error for a wrong type is less specific.

### A format of your own

A `Serializer` has one method for each type of the data model. Scalars write a value. Compound methods (`serialize_seq`, `serialize_struct`...) return a helper that receives the elements one by one, and then `end()`. The exercise writes one that flattens any value into environment variables:

```
APP_TIMEOUT=1m30s
APP_ENV_GREETING='it'\''s open'
APP_SERVICE_0_KIND=http
APP_SERVICE_0_ROUTES_1=/cart
```

It handles every `Serialize` type in existence, and knows none of them. For a kind of compound that the format cannot express, use the associated type `Impossible<(), Error>` and return an error.

## Borrowing from the input

The `'de` lifetime is the lifetime of the input. A struct can hold slices of it, with no copies:

```rust
#[derive(Deserialize)]
struct Borrowed<'a> {
    plain: &'a str,
    #[serde(borrow)]
    maybe: Cow<'a, str>,
}
```

A JSON string with an escape has to be decoded, so there is nothing to borrow. `&str` then fails (`invalid type: string "a\nc", expected a borrowed string`), while `Cow` allocates only in that case. Use `String` until a profile says otherwise.

`T: DeserializeOwned` means "borrows nothing from the input". Functions that read from a file or a socket (`from_reader`) require it.

## Choosing a format

| Format | Good for | Watch out for |
|--------|----------|---------------|
| JSON | APIs, logs | no comments, no NaN, keys are strings |
| TOML | configuration written by people | no null; awkward when deeply nested |
| postcard | embedded systems, storage, internal messages | not self-describing: both sides need the same types |

`Reading { sensor: "roof", celsius: 21.5, ok: true }` takes 42 bytes in JSON and 10 in postcard, because postcard writes neither names nor types. For the same reason, anything that needs `deserialize_any` fails there. That includes `Value`, `untagged` and internally tagged enums: the bytes are written without complaint, and reading them returns `WontImplement`. With a binary format, test the round trip, not just the writing.

Such formats also make any change to a struct (a new field, a reordered one) incompatible with old data. Store a version number next to it.

## Debugging tips

- **Read the position**: serde_json gives a line and column, and toml quotes the line:

  ```
  TOML parse error at line 5, column 1
    |
  5 | worker = 8
    | ^^^^^^
  unknown field `worker`, expected one of `name`, `version`, `timeout`, `listen`, `workers`, `env`, `service`
  ```

- **Which field?** In a deep document, `invalid type: null, expected u16` is not enough. The crate `serde_path_to_error` wraps a deserializer and reports the path, such as `service[3].port`.
- **What does serde see?** Serialize a value that you built in Rust, and compare the output with the data that fails to load. The difference is usually a renamed field or an enum representation.
- **Parse in two steps**: text to `Value`, then `serde_json::from_value::<T>`. If the first step fails, the syntax is wrong. If the second fails, the shape is.
- **An `untagged` enum does not match**: deserialize the variant's struct directly, to see the real error.
- **See the generated code**: `cargo install cargo-expand`, then `cargo expand model`.

## Common pitfalls

- `f64::NAN` becomes `null` in JSON without an error, and `null` cannot be read back as an `f64`.
- Map keys that are not strings or numbers: `key must be a string`, at run time.
- `HashMap` fields: the order changes between runs, which breaks diffs, hashes and snapshot tests. Use `BTreeMap`.
- Integers above 2^53 in JSON: Rust writes them correctly, but JavaScript rounds them. Send them as strings.
- `serde_json::from_reader` on a bare `File`: it reads byte by byte. Wrap it in a `BufReader`, or read the file into a `String` first.
- Deriving `Serialize` on a type with secrets, and then logging it. Use `#[serde(skip_serializing)]`.

## Further reading

- *serde.rs*: attributes, enum representations, implementing a `Serializer`
- docs.rs: `serde_json`, `toml`, `postcard`
- RFC 8259 (JSON), toml.io (TOML)
