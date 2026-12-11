//! An ordered key-value store, saved as a text file with one `key<TAB>value`
//! line per entry.
//!
//! ```
//! use kv_core::Store;
//! let mut store = Store::new();
//! store.set("user:1", "ada");
//! store.set("user:2", "grace");
//! assert_eq!(store.get("user:1"), Some("ada"));
//! assert_eq!(store.with_prefix("user:").count(), 2);
//! ```
//!
//! Optional features:
//! - `json`: [`Store::to_json`] and [`Store::from_json`].

// The module tree. `mod store;` loads src/store.rs; its own `mod prefix;`
// loads src/store/prefix.rs.
mod error;
mod store;

/// The file format: public, so other tools can read and write it too.
pub mod codec;

// Compiled only with the feature: the module does not exist otherwise.
#[cfg(feature = "json")]
mod json;

// Re-exports: users write `kv_core::Store`, not `kv_core::store::Store`. The
// module layout stays an internal detail that can change freely.
pub use error::Error;
pub use store::Store;

/// Everything most users need: `use kv_core::prelude::*;`.
pub mod prelude {
    pub use crate::{Error, Store};
}
