//! Raw bindings to the C library in `csrc/`, and nothing else. Use the
//! `csv` crate, which is safe.
//!
//! `bindings.rs` is generated, and committed so that building needs neither
//! bindgen nor libclang. After changing `csv.h`, run `./regenerate.sh`.
#![allow(non_camel_case_types)]

mod bindings;
pub use bindings::*;
