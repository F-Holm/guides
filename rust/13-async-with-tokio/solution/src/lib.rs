//! pingmon: checks that TCP services accept connections, concurrently, on a
//! schedule, and reports when one goes up or down.

pub mod monitor;
pub mod probe;

pub use monitor::{Config, Event, Summary, run};
pub use probe::{Connector, Status, Target, Tcp, probe, probe_all};
