//! A paste server over plain TCP, with the standard library only (plus
//! `ctrlc` in the server binary): a binary protocol of length-prefixed
//! frames, a thread per connection, and a clean shutdown.

pub mod client;
pub mod proto;
pub mod server;

pub use client::Client;
pub use proto::{Frame, MAX_PAYLOAD, read_frame, write_frame};
pub use server::{Config, Handle, Server};
