//! Topics, each a `broadcast` channel: every subscriber has its own
//! receiver, and gets every message published after it subscribed.

use std::collections::HashMap;
use std::sync::{Arc, Mutex};

use tokio::sync::broadcast;

/// A message as it goes on the wire, already formatted: `MSG topic text`.
/// `Arc<str>`: cloning it for each subscriber copies a pointer, not the text.
pub type Message = Arc<str>;

pub struct Broker {
    topics: Mutex<HashMap<String, broadcast::Sender<Message>>>,
    capacity: usize,
}

impl Broker {
    /// `capacity`: how many messages a topic keeps for its slowest
    /// subscriber. One that falls further behind skips messages (`Lagged`).
    pub fn new(capacity: usize) -> Broker {
        Broker {
            topics: Mutex::default(),
            capacity,
        }
    }

    pub fn subscribe(&self, topic: &str) -> broadcast::Receiver<Message> {
        let mut topics = self.topics.lock().unwrap();
        match topics.get(topic) {
            Some(tx) => tx.subscribe(),
            None => {
                let (tx, rx) = broadcast::channel(self.capacity);
                topics.insert(topic.to_string(), tx);
                rx
            }
        }
    }

    /// Returns how many subscribers will receive the message.
    pub fn publish(&self, topic: &str, text: &str) -> usize {
        let mut topics = self.topics.lock().unwrap();
        let Some(tx) = topics.get(topic) else {
            return 0;
        };
        match tx.send(format!("MSG {topic} {text}").into()) {
            Ok(receivers) => receivers,
            Err(_) => {
                // Nobody listens any more: forget the topic.
                topics.remove(topic);
                0
            }
        }
    }

    /// Every topic with subscribers, and how many, sorted by name.
    pub fn topics(&self) -> Vec<(String, usize)> {
        let mut topics = self.topics.lock().unwrap();
        topics.retain(|_, tx| tx.receiver_count() > 0);
        let mut list: Vec<(String, usize)> = topics
            .iter()
            .map(|(name, tx)| (name.clone(), tx.receiver_count()))
            .collect();
        list.sort();
        list
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[tokio::test]
    async fn delivers_to_current_subscribers_only() {
        let broker = Broker::new(8);
        assert_eq!(broker.publish("news", "nobody hears this"), 0);
        let mut a = broker.subscribe("news");
        let mut b = broker.subscribe("news");
        assert_eq!(broker.publish("news", "hello"), 2);
        assert_eq!(&*a.recv().await.unwrap(), "MSG news hello");
        assert_eq!(&*b.recv().await.unwrap(), "MSG news hello");
        drop(b);
        assert_eq!(broker.topics(), [("news".to_string(), 1)]);
        drop(a);
        assert_eq!(broker.publish("news", "gone"), 0);
        assert!(broker.topics().is_empty());
    }

    #[tokio::test]
    async fn slow_subscribers_lag() {
        let broker = Broker::new(4);
        let mut rx = broker.subscribe("t");
        for i in 0..10 {
            broker.publish("t", &i.to_string());
        }
        // The channel kept the last 4; the first 6 are gone for this receiver.
        assert_eq!(rx.recv().await, Err(broadcast::error::RecvError::Lagged(6)));
        assert_eq!(&*rx.recv().await.unwrap(), "MSG t 6");
    }
}
