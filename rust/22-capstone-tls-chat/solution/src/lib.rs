//! A multi-room chat over mutual TLS.
//!
//! ```text
//!  socket -> session (reader) --Event--> hub task --line--> outbox -> session (writer) -> socket
//! ```
//!
//! - [`hub`]: the rules of the chat, with no I/O and no concurrency.
//! - [`server`]: one task owns the hub; each connection has its own task,
//!   and they talk through channels.
//! - [`outbox`]: the queue of lines for one client, with a limit.
//! - [`tls`]: configurations, and identities from certificates.

pub mod hub;
pub mod outbox;
pub mod server;
pub mod tls;
