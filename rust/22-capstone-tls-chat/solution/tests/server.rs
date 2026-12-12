//! The server in this process, with several clients.
mod common;

use std::time::Duration;

use common::Running;
use tls_chat::server::{Options, Totals};

#[tokio::test(flavor = "multi_thread")]
async fn a_conversation() {
    let s = Running::start("conversation", &["alice", "bob"], Options::default()).await;
    let mut alice = s.login("alice").await;
    let mut bob = s.login("bob").await;
    alice.expect("* bob joined #lobby").await;

    alice.say("hi bob").await;
    alice.expect("<alice> hi bob").await;
    bob.expect("<alice> hi bob").await;

    bob.say("/join #dev").await;
    bob.expect("* bob joined #dev").await;
    alice.expect("* bob left #lobby").await;
    alice.say("/msg bob psst").await;
    alice.expect("[private to bob] psst").await;
    bob.expect("[private] <alice> psst").await;

    bob.say("/quit").await;
    bob.expect("* bye").await;
    bob.expect_end().await;
    let totals = s.stop().await;
    assert_eq!(
        totals,
        Totals {
            connections: 2,
            logins: 2,
            too_slow: 0,
            lines: 4
        }
    );
    alice.expect("* server shutting down").await;
    alice.expect_end().await;
}

#[tokio::test(flavor = "multi_thread")]
async fn one_connection_for_each_name() {
    let s = Running::start("duplicate", &["alice"], Options::default()).await;
    let mut first = s.login("alice").await;
    let mut second = s.connect("alice").await;
    second.expect("! alice is already connected").await;
    second.expect_end().await;
    // The refusal did not disturb the first one...
    first.say("still here").await;
    first.expect("<alice> still here").await;
    // ...and its name is free once it leaves.
    first.say("/quit").await;
    first.expect("* bye").await;
    first.expect_end().await;
    s.login("alice").await;
}

#[tokio::test(flavor = "multi_thread")]
async fn certificates_decide_who_enters() {
    let s = Running::start("identity", &["Not A Name"], Options::default()).await;
    // With TLS 1.3 the refusal arrives with the first read.
    let refused = s
        .connect("mallory")
        .await
        .next()
        .await
        .unwrap()
        .unwrap_err();
    assert!(refused.contains("received fatal alert"), "{refused}");
    let mut odd = s.connect("Not A Name").await;
    odd.expect("! invalid user name in the certificate: \"Not A Name\"")
        .await;
    odd.expect_end().await;
    assert_eq!(s.stop().await.logins, 0);
}

/// The client does not read, and the others keep talking. The server must
/// drop it, and nobody else may notice anything but its departure.
#[tokio::test(flavor = "multi_thread")]
async fn a_slow_reader_is_disconnected() {
    let options = Options {
        max_queue: 64 * 1024,
        ..Options::default()
    };
    let s = Running::start("slow", &["alice", "sloth"], options).await;
    let mut alice = s.login("alice").await;
    let _sloth = s.connect_with("sloth", Some(4096)).await;
    alice.expect("* sloth joined #lobby").await;

    let text = "x".repeat(1000);
    let mut sent = 0;
    loop {
        alice.say(&text).await;
        sent += 1;
        match alice.next().await.unwrap().unwrap().as_str() {
            "* sloth left #lobby" => break,
            line => assert!(line.starts_with("<alice> x"), "{line}"),
        }
        assert!(sent < 50_000, "the slow client is still connected");
    }
    println!("disconnected after {sent} lines");
    assert_eq!(s.stop().await.too_slow, 1);
}

#[tokio::test(flavor = "multi_thread")]
async fn a_silent_user_is_disconnected() {
    let options = Options {
        idle_timeout: Duration::from_millis(200),
        ..Options::default()
    };
    let s = Running::start("idle", &["alice"], options).await;
    let mut alice = s.login("alice").await;
    alice.expect_end().await;
}

/// An abrupt end: no /quit, no close_notify.
#[tokio::test(flavor = "multi_thread")]
async fn a_client_that_vanishes_leaves_the_room() {
    let s = Running::start("vanish", &["alice", "bob"], Options::default()).await;
    let mut alice = s.login("alice").await;
    drop(s.login("bob").await);
    alice.expect("* bob joined #lobby").await;
    alice.expect("* bob left #lobby").await;
}

/// Order and completeness: everyone sees every line, in the same order.
#[tokio::test(flavor = "multi_thread")]
async fn everyone_sees_the_same_conversation() {
    const USERS: [&str; 8] = ["a", "b", "c", "d", "e", "f", "g", "h"];
    const LINES: usize = 50;
    let s = Running::start("order", &USERS, Options::default()).await;
    let mut clients = Vec::new();
    for user in USERS {
        clients.push(s.login(user).await);
    }
    let tasks: Vec<_> = clients
        .into_iter()
        .map(|mut client| {
            tokio::spawn(async move {
                for i in 0..LINES {
                    client.say(&format!("line {i}")).await;
                }
                let mut seen = Vec::new();
                while seen.len() < USERS.len() * LINES {
                    let line = client.next().await.unwrap().unwrap();
                    if line.starts_with('<') {
                        seen.push(line);
                    }
                }
                (client, seen)
            })
        })
        .collect();
    let mut results = Vec::new();
    for task in tasks {
        results.push(task.await.unwrap()); // keeps every client connected
    }
    for (_, seen) in &results {
        assert!(seen == &results[0].1);
    }
    let from_a: Vec<_> = results[0]
        .1
        .iter()
        .filter(|l| l.starts_with("<a>"))
        .collect();
    assert_eq!(from_a.len(), LINES);
    assert!(
        from_a
            .iter()
            .enumerate()
            .all(|(i, line)| **line == format!("<a> line {i}"))
    );
}
