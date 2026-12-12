//! The router is a tower `Service`: `oneshot` sends it one request and
//! returns the response, with no socket and no server.
use axum::Router;
use axum::body::Body;
use axum::http::{HeaderMap, Method, Request, StatusCode, header};
use http_body_util::BodyExt;
use serde_json::{Value, json};
use shorty::{AppState, app};
use tower::ServiceExt;

const TOKEN: &str = "s3cret";

struct Reply {
    status: StatusCode,
    headers: HeaderMap,
    body: String,
}

impl Reply {
    fn json(&self) -> Value {
        serde_json::from_str(&self.body).unwrap_or_else(|e| panic!("not JSON ({e}): {}", self.body))
    }
}

async fn send(
    app: &Router,
    method: Method,
    uri: &str,
    body: Option<&str>,
    headers: &[(&str, &str)],
) -> Reply {
    let mut request = Request::builder().method(method).uri(uri);
    for (k, v) in headers {
        request = request.header(*k, *v);
    }
    let request = match body {
        Some(b) => request
            .header(header::CONTENT_TYPE, "application/json")
            .body(Body::from(b.to_string())),
        None => request.body(Body::empty()),
    }
    .unwrap();
    // `clone()` is cheap: the router is a set of Arcs.
    let response = app.clone().oneshot(request).await.unwrap();
    let status = response.status();
    let headers = response.headers().clone();
    let bytes = response.into_body().collect().await.unwrap().to_bytes();
    Reply {
        status,
        headers,
        body: String::from_utf8(bytes.to_vec()).unwrap(),
    }
}

fn new_app() -> Router {
    app(AppState::new(TOKEN))
}

#[tokio::test]
async fn create_redirect_and_count() {
    let app = new_app();
    let r = send(
        &app,
        Method::POST,
        "/api/links",
        Some(r#"{"url": "https://www.rust-lang.org", "slug": "rust"}"#),
        &[],
    )
    .await;
    assert_eq!(r.status, StatusCode::CREATED);
    assert_eq!(r.headers[header::LOCATION], "/api/links/rust");
    assert_eq!(
        r.json(),
        json!({"slug": "rust", "url": "https://www.rust-lang.org", "hits": 0})
    );

    for _ in 0..3 {
        let r = send(&app, Method::GET, "/rust", None, &[]).await;
        assert_eq!(r.status, StatusCode::TEMPORARY_REDIRECT);
        assert_eq!(r.headers[header::LOCATION], "https://www.rust-lang.org");
    }
    let r = send(&app, Method::GET, "/api/links/rust", None, &[]).await;
    assert_eq!(r.json()["hits"], 3);
}

#[tokio::test]
async fn generated_slugs_and_pagination() {
    let app = new_app();
    for i in 0..5 {
        let body = format!(r#"{{"url": "https://example.com/{i}"}}"#);
        let r = send(&app, Method::POST, "/api/links", Some(&body), &[]).await;
        assert_eq!(r.status, StatusCode::CREATED);
        assert_eq!(r.json()["slug"], (i + 1).to_string());
    }
    let r = send(&app, Method::GET, "/api/links?offset=1&limit=2", None, &[]).await;
    let page = r.json();
    assert_eq!(page["total"], 5);
    let slugs: Vec<&str> = page["items"]
        .as_array()
        .unwrap()
        .iter()
        .map(|l| l["slug"].as_str().unwrap())
        .collect();
    assert_eq!(slugs, ["2", "3"]);

    let r = send(&app, Method::GET, "/api/links?limit=500", None, &[]).await;
    assert_eq!(
        (r.status, r.json()),
        (
            StatusCode::UNPROCESSABLE_ENTITY,
            json!({"error": "limit must be between 1 and 100"})
        )
    );
    let r = send(&app, Method::GET, "/api/links?limit=many", None, &[]).await;
    assert_eq!(r.status, StatusCode::BAD_REQUEST);
    assert!(
        r.json()["error"]
            .as_str()
            .unwrap()
            .contains("limit: invalid digit"),
        "{}",
        r.body
    );
}

#[tokio::test]
async fn validation_and_conflicts() {
    let app = new_app();
    let cases = [
        (
            r#"{"url": "ftp://example.com"}"#,
            StatusCode::UNPROCESSABLE_ENTITY,
            "not an http(s) URL: \"ftp://example.com\"",
        ),
        (
            r#"{"url": "https://x.example", "slug": "No Caps"}"#,
            StatusCode::UNPROCESSABLE_ENTITY,
            "invalid slug \"No Caps\": 3-32 of [a-z0-9-]",
        ),
        (
            r#"{"url": "https://x.example", "slug": "api"}"#,
            StatusCode::UNPROCESSABLE_ENTITY,
            "invalid slug \"api\": 3-32 of [a-z0-9-]",
        ),
    ];
    for (body, status, error) in cases {
        let r = send(&app, Method::POST, "/api/links", Some(body), &[]).await;
        assert_eq!(
            (r.status, r.json()),
            (status, json!({ "error": error })),
            "{body}"
        );
    }
    send(
        &app,
        Method::POST,
        "/api/links",
        Some(r#"{"url": "https://a.example", "slug": "dup"}"#),
        &[],
    )
    .await;
    let r = send(
        &app,
        Method::POST,
        "/api/links",
        Some(r#"{"url": "https://b.example", "slug": "dup"}"#),
        &[],
    )
    .await;
    assert_eq!(
        (r.status, r.json()),
        (
            StatusCode::CONFLICT,
            json!({"error": "slug \"dup\" is taken"})
        )
    );
}

#[tokio::test]
async fn bad_bodies_get_json_errors_with_the_right_status() {
    let app = new_app();
    let r = send(&app, Method::POST, "/api/links", Some("{not json"), &[]).await;
    assert_eq!(r.status, StatusCode::BAD_REQUEST);
    let r = send(
        &app,
        Method::POST,
        "/api/links",
        Some(r#"{"link": "https://x.example"}"#),
        &[],
    )
    .await;
    assert_eq!(r.status, StatusCode::UNPROCESSABLE_ENTITY);
    assert!(
        r.json()["error"]
            .as_str()
            .unwrap()
            .contains("unknown field `link`"),
        "{}",
        r.body
    );
    // No Content-Type: application/json.
    let r = send(&app, Method::POST, "/api/links", None, &[]).await;
    assert_eq!(r.status, StatusCode::UNSUPPORTED_MEDIA_TYPE);
    // Over the 16 KiB body limit.
    let huge = format!(r#"{{"url": "https://x.example/{}"}}"#, "a".repeat(20_000));
    let r = send(&app, Method::POST, "/api/links", Some(&huge), &[]).await;
    assert_eq!(r.status, StatusCode::PAYLOAD_TOO_LARGE);
}

#[tokio::test]
async fn deleting_needs_the_token() {
    let app = new_app();
    send(
        &app,
        Method::POST,
        "/api/links",
        Some(r#"{"url": "https://x.example", "slug": "gone"}"#),
        &[],
    )
    .await;
    let r = send(&app, Method::DELETE, "/api/links/gone", None, &[]).await;
    assert_eq!(r.status, StatusCode::UNAUTHORIZED);
    assert_eq!(r.headers[header::WWW_AUTHENTICATE], "Bearer");
    let r = send(
        &app,
        Method::DELETE,
        "/api/links/gone",
        None,
        &[("authorization", "Bearer wrong")],
    )
    .await;
    assert_eq!(r.status, StatusCode::UNAUTHORIZED);
    let auth = format!("Bearer {TOKEN}");
    let r = send(
        &app,
        Method::DELETE,
        "/api/links/gone",
        None,
        &[("authorization", &auth)],
    )
    .await;
    assert_eq!((r.status, r.body.as_str()), (StatusCode::NO_CONTENT, ""));
    let r = send(
        &app,
        Method::DELETE,
        "/api/links/gone",
        None,
        &[("authorization", &auth)],
    )
    .await;
    assert_eq!(r.status, StatusCode::NOT_FOUND);
    // GET on the same path needs no token.
    let r = send(&app, Method::GET, "/api/links/gone", None, &[]).await;
    assert_eq!(r.status, StatusCode::NOT_FOUND);
}

#[tokio::test]
async fn middleware_headers_and_fallbacks() {
    let app = new_app();
    let r = send(&app, Method::GET, "/health", None, &[]).await;
    assert_eq!((r.status, r.body.as_str()), (StatusCode::OK, "ok"));
    assert_eq!(r.headers["x-request-id"], "1");
    assert!(
        r.headers["x-response-time"]
            .to_str()
            .unwrap()
            .ends_with(" ms")
    );
    // A client-supplied id is kept, not replaced.
    let r = send(
        &app,
        Method::GET,
        "/health",
        None,
        &[("x-request-id", "abc-123")],
    )
    .await;
    assert_eq!(r.headers["x-request-id"], "abc-123");

    let r = send(&app, Method::GET, "/no/such/page", None, &[]).await;
    assert_eq!(
        (r.status, r.json()),
        (
            StatusCode::NOT_FOUND,
            json!({"error": "no route for /no/such/page"})
        )
    );
    let r = send(&app, Method::PUT, "/api/links", None, &[]).await;
    assert_eq!(r.status, StatusCode::METHOD_NOT_ALLOWED);
    assert_eq!(r.headers[header::ALLOW], "GET,HEAD,POST");
}

#[tokio::test]
async fn over_a_real_socket() {
    use tokio::io::{AsyncReadExt, AsyncWriteExt};
    let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
    let addr = listener.local_addr().unwrap();
    tokio::spawn(async move { axum::serve(listener, new_app()).await.unwrap() });
    let mut stream = tokio::net::TcpStream::connect(addr).await.unwrap();
    stream
        .write_all(b"GET /health HTTP/1.1\r\nHost: test\r\nConnection: close\r\n\r\n")
        .await
        .unwrap();
    let mut response = String::new();
    stream.read_to_string(&mut response).await.unwrap();
    assert!(response.starts_with("HTTP/1.1 200 OK\r\n"), "{response}");
    assert!(response.ends_with("\r\n\r\nok"), "{response}");
}
