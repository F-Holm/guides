# 17 · Exercise: `confconv`, a configuration converter

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crates `serde` 1 (feature `derive`), `serde_json` 1 and `toml` 0.9; for the tests, `postcard` 1 (feature `use-std`) (Cargo downloads them)
- A POSIX `sh`, for one test

## Goal

Read a deployment configuration from JSON or TOML, validate it through its types, and write it as JSON, TOML or environment variables. The environment format does not exist in any crate here: you write its `Serializer`.

## The configuration

```toml
name = "shop"
version = "1.4.2"          # a string in the file, three numbers in Rust
timeout = "90s"            # or a number of seconds: 90
listen = "127.0.0.1:8080"
workers = 8                # optional, default 4

[env]                      # optional
LOG = "info"

[[service]]                # zero or more, of three kinds
kind = "http"
port = 8080
routes = ["/", "/cart"]    # optional
tls = true                 # optional, default false

[[service]]
kind = "worker"
queue = "emails"
concurrency = 2            # optional, default 1

[[service]]
kind = "cron"
schedule = "0 3 * * *"
command = "backup --all"
```

## Requirements

1. **The model** uses derives and attributes:
   - unknown top-level fields are errors;
   - the field `services` is called `service` in the files;
   - `Service` is an internally tagged enum, with lowercase names;
   - optional fields have defaults, and empty or false ones are left out of the output (`env`, `routes`, `tls`);
   - the output is always in the same order.
2. **`Version`** implements `Serialize` (with `collect_str`) and `Deserialize` (with a `Visitor`) by hand. It is the string `MAJOR.MINOR.PATCH`. A number in its place gives an error that says what was expected.
3. **A `duration` module** for `#[serde(with = ...)]`:
   - it reads strings such as `"1h30m"`, `"90s"` and `"250ms"`, with units in order and not repeated, or a non-negative integer number of seconds;
   - it writes the shortest form: `"90s"` comes out as `"1m30s"`.
4. **An `env` module** with `to_string<T: Serialize + ?Sized>(value: &T, prefix: &str)`:
   - nested names are joined with `_` and uppercased, `-` becomes `_`, and list elements are numbered from 0;
   - `None` writes nothing;
   - values that need it are quoted for a POSIX shell;
   - a map key that cannot be part of a variable name is an error, and so are tuple and struct variants.
5. **`confconv FILE.{json,toml} json|toml|env`** writes to standard output. Errors go to standard error with the file's name and exit code 1. Wrong usage exits with 2.
6. **Tests**:
   - round trips through JSON and TOML, and stable output;
   - defaults and omitted fields;
   - the text of the errors: an unknown field, an unknown `kind`, a number out of range, a missing field, a bad version, a negative duration;
   - a real `sh` evaluates the `env` output and prints a value with a quote and a space in it;
   - small experiments that confirm the theory: the four enum representations, borrowed strings, `flatten`, and what postcard can and cannot read.

## Example

```console
$ cargo run -q -- data/shop.toml env
APP_NAME=shop
APP_VERSION=1.4.2
APP_TIMEOUT=1m30s
APP_LISTEN=127.0.0.1:8080
APP_WORKERS=4
APP_ENV_GREETING='it'\''s open'
APP_ENV_LOG=info
APP_SERVICE_0_KIND=http
APP_SERVICE_0_PORT=8080
APP_SERVICE_0_ROUTES_0=/
APP_SERVICE_0_ROUTES_1=/cart
APP_SERVICE_0_TLS=true
APP_SERVICE_1_KIND=worker
APP_SERVICE_1_QUEUE=emails
APP_SERVICE_1_CONCURRENCY=1
APP_SERVICE_2_KIND=cron
APP_SERVICE_2_SCHEDULE='0 3 * * *'
APP_SERVICE_2_COMMAND='backup --all'
$ cargo run -q -- data/typo.toml json
confconv: data/typo.toml: TOML parse error at line 5, column 1
  |
5 | worker = 8
  | ^^^^^^
unknown field `worker`, expected one of `name`, `version`, `timeout`, `listen`, `workers`, `env`, `service`
$ cargo run -q -- data/bad-version.json toml
confconv: data/bad-version.json: invalid type: floating point `1.4`, expected a version string like "1.4.2" at line 3 column 16
```

## Questions

1. `deny_unknown_fields` is on `Config`. Is a typo inside a `[[service]]` table (`prot = 80`, next to a correct `port`) reported? Try it, then add the attribute to `Service`.
2. Change `Service` to the external, adjacent and untagged representations. What does the TOML file look like in each case? With `untagged`, what does the error say when `port` is misspelled?
3. Can postcard write a `Config`? Can it read it back? Which two parts of the model are the problem?
4. Remove `visit_i64` from the duration's visitor. Which format stops accepting `timeout = 90`, and why not the other?
5. Two different keys in `[env]` can produce the same variable name. Find a pair. What should the serializer do?
6. Why does the env format have no reader? What information would a `Deserializer` need that the `NAME=value` lines have lost?

## Stretch goals

- Validate across fields, such as no two HTTP services on the same port, with `#[serde(try_from = "RawConfig")]`.
- Let environment variables override the file: `APP_WORKERS=8 confconv shop.toml json`.
- Report the path of an error (`service[2].port`) with `serde_path_to_error`.
- Add `yaml` output by writing a second `Serializer`, with indentation instead of prefixes.
