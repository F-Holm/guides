//! pubsubd: a publish/subscribe message broker over TCP, built on tokio.
//!
//! The protocol is line-based, so `nc` is a usable client:
//!
//! ```text
//! SUB topic            -> OK subscribed topic
//! UNSUB topic          -> OK unsubscribed topic
//! PUB topic message    -> OK delivered to N
//! TOPICS               -> TOPICS name:subscribers ...
//! PING                 -> PONG
//! STATS                -> STATS connections=.. active=.. published=.. delivered=..
//! QUIT                 -> BYE
//! (pushed)             <- MSG topic message
//! (pushed)             <- LAGGED topic N       (N messages were skipped: too slow)
//! ```

pub mod broker;
pub mod protocol;
pub mod server;

pub use broker::Broker;
pub use protocol::{Command, parse};
pub use server::{Config, Server, Snapshot, Stats};
