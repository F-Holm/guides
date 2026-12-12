//! confconv: a deployment configuration, read from JSON or TOML and written
//! as JSON, TOML or environment variables, all through serde.

pub mod duration;
pub mod env;
pub mod format;
pub mod model;

pub use format::{Error, Format, parse, render};
pub use model::{Config, Service, Version};
