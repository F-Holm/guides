//! Real connections on the loopback interface.
use std::time::Duration;

use pingmon::{Status, Tcp, probe};
use tokio::net::TcpListener;

/// A port with nothing listening: bind one, note its number, close it.
async fn closed_port() -> u16 {
    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
    listener.local_addr().unwrap().port()
}

#[tokio::test]
async fn up_and_down() {
    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
    let addr = listener.local_addr().unwrap().to_string();
    // The kernel completes the handshake even before accept() is called.
    assert!(probe(&Tcp, &addr, Duration::from_secs(2)).await.is_up());

    let port = closed_port().await;
    let status = probe(&Tcp, &format!("127.0.0.1:{port}"), Duration::from_secs(2)).await;
    match status {
        Status::Down { reason } => assert!(reason.contains("refused"), "{reason}"),
        up => panic!("expected down, got {up}"),
    }
}

#[tokio::test]
async fn the_binary_runs_rounds_and_reports() {
    let listener = TcpListener::bind("127.0.0.1:0").await.unwrap();
    let up = listener.local_addr().unwrap();
    let down = closed_port().await;
    let out = tokio::process::Command::new(env!("CARGO_BIN_EXE_pingmon"))
        .args(["--rounds", "2", "--interval", "1", "--timeout", "500"])
        .arg(format!("web={up}"))
        .arg(format!("db=127.0.0.1:{down}"))
        .output()
        .await
        .unwrap();
    let stdout = String::from_utf8(out.stdout).unwrap();
    let lines: Vec<&str> = stdout.lines().collect();
    assert_eq!(out.status.code(), Some(1), "{stdout}");
    assert!(lines[0].starts_with("web  up ("), "{stdout}");
    assert!(
        lines[1].starts_with("db   down (Connection refused"),
        "{stdout}"
    );
    assert_eq!(lines[2], "2 round(s)");
    assert!(lines[3].starts_with("web  up 2/2, avg "), "{stdout}");
    assert_eq!(lines[4], "db   up 0/2");
}
