//! relay: a producer passes messages to a consumer through a channel. Both
//! record what they do in a shared log.
use std::sync::{Arc, Mutex, mpsc};
use std::thread;

fn main() {
    let log = Arc::new(Mutex::new(Vec::new()));
    let (tx, rx) = mpsc::sync_channel::<String>(0); // no buffer: send waits for recv

    let producer = {
        let log = Arc::clone(&log);
        thread::Builder::new()
            .name("producer".into())
            .spawn(move || {
                for i in 0..5 {
                    // The guard is a temporary: unlocked at the end of this
                    // statement, so `send` never waits with the lock held.
                    log.lock().unwrap().push(format!("sent {i}"));
                    tx.send(format!("message {i}")).unwrap();
                }
            })
            .unwrap()
    };
    let consumer = {
        let log = Arc::clone(&log);
        thread::Builder::new()
            .name("consumer".into())
            .spawn(move || {
                for message in rx {
                    log.lock().unwrap().push(format!("got {message}"));
                }
            })
            .unwrap()
    };
    producer.join().unwrap();
    consumer.join().unwrap();
    let log = log.lock().unwrap();
    let sent = log.iter().filter(|l| l.starts_with("sent")).count();
    println!(
        "{} log entries: {sent} sent, {} received",
        log.len(),
        log.len() - sent
    );
}
