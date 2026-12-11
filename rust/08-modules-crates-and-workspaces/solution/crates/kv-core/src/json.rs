//! JSON import and export, compiled only with the `json` feature. Adds
//! methods to `Store` from another module: an `impl` block can live anywhere
//! in the crate that defines the type.

use crate::{Error, Store};

impl Store {
    /// The store as a JSON object, keys in order.
    pub fn to_json(&self) -> String {
        // A BTreeMap serializes as an object; serializing a map of strings cannot fail.
        serde_json::to_string_pretty(&self.entries).unwrap_or_default()
    }

    /// Reads a JSON object of strings.
    pub fn from_json(text: &str) -> Result<Store, Error> {
        Ok(Store {
            entries: serde_json::from_str(text).map_err(Error::Json)?,
        })
    }
}
