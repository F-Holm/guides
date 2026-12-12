# 16 · HTTP with axum

## Goals

- Build a JSON HTTP API with axum: routing, handlers, extractors, responses.
- (De)serialize request and response bodies with serde.
- Turn errors into HTTP responses with one error type.
- Add middleware: your own functions, and tower-http layers (tracing, request ids, timeouts, body limits).
- Test the whole application without opening a socket.

## The stack

| Crate | Role |
|-------|------|
| `hyper` | HTTP/1 and HTTP/2 on top of tokio's sockets |
| `tower` | the `Service` trait: an async function from request to response, plus `Layer`s that wrap services |
| `tower-http` | ready-made HTTP layers: tracing, CORS, compression, timeouts, request ids |
| `axum` | routing and extractors on top of all three |

An axum `Router` **is** a tower `Service`. Middleware is a `Layer` that wraps it. That is why tower-http's layers work in axum, and why a test can call the router directly.

## Routes and handlers

```rust
let app = Router::new()
    .route("/health", get(|| async { "ok" }))
    .route("/{slug}", get(routes::redirect))              // path parameter (axum 0.8 syntax)
    .nest("/api", Router::new()
        .route("/links", get(routes::list).post(routes::create))
        .route("/links/{slug}", get(routes::show).delete(routes::delete)))
    .fallback(routes::not_found)
    .with_state(state);

let listener = tokio::net::TcpListener::bind("127.0.0.1:8080").await?;
axum::serve(listener, app).with_graceful_shutdown(shutdown_signal).await?;
```

A handler is an `async fn` whose **arguments are extractors** and whose **return type implements `IntoResponse`**:

```rust
pub async fn show(
    State(state): State<AppState>,       // shared application state
    Path(slug): Path<String>,            // from /links/{slug}
) -> Result<Json<Link>, AppError> {
    let store = state.store.read().unwrap();
    let link = store.get(&slug).ok_or_else(|| AppError::NotFound(format!("no link {slug:?}")))?;
    Ok(Json(link.clone()))
}
```

- Routes match exactly, and `/{slug}` matches one segment. A path that matches no route goes to the fallback. A path that matches with the wrong method gets **405** with an `Allow` header, for free.
- Route order does not matter. A static segment (`/health`) wins over a parameter (`/{slug}`).

## Extractors

| Extractor | From | Fails with |
|-----------|------|-----------|
| `Path<T>` | path parameters | 400 |
| `Query<T>` | the query string, via serde | 400 |
| `Json<T>` | the body, if `Content-Type: application/json` | 415 (wrong type), 400 (bad syntax), 422 (wrong fields), 413 (too large) |
| `State<S>` | the router's state | — |
| `HeaderMap`, `Method`, `Uri` | the request | — |
| `Request` | everything (must be last) | — |

Extractors that read the body (`Json`, `String`, `Bytes`, `Request`) must be the **last** argument: the body can only be consumed once. `Option<T>` and `Result<T, Rejection>` make an extractor's failure your handler's problem instead of an automatic error response.

### Query and JSON with serde

```rust
#[derive(Deserialize)]
#[serde(deny_unknown_fields)]          // {"link": ...} is a 422, not silently ignored
pub struct NewLink { pub url: String, pub slug: Option<String> }

#[derive(Deserialize)]
pub struct ListQuery {
    #[serde(default)] pub offset: usize,
    #[serde(default = "default_limit")] pub limit: usize,     // ?limit=5
}

#[derive(Serialize)]
pub struct Link { pub slug: String, pub url: String, pub hits: u64, #[serde(skip)] pub seq: u64 }
```

Exercise 17 covers serde in depth.

## Responses

Anything implementing `IntoResponse` can be returned: `&str` and `String` (text), `Json<T>`, `StatusCode`, `Redirect`, and **tuples** that add a status and headers in front:

```rust
Ok((StatusCode::CREATED, [(header::LOCATION, location)], Json(link)))
```

```console
$ curl -si -X POST localhost:8080/api/links -H 'content-type: application/json' \
       -d '{"url": "https://www.rust-lang.org", "slug": "rust"}'
HTTP/1.1 201 Created
content-type: application/json
location: /api/links/rust
x-response-time: 0.112 ms
x-request-id: 1
content-length: 58

{"slug":"rust","url":"https://www.rust-lang.org","hits":0}
$ curl -si localhost:8080/rust
HTTP/1.1 307 Temporary Redirect
location: https://www.rust-lang.org
```

A shortener uses **307** (temporary), not 308 (permanent). Browsers cache permanent redirects and stop asking, so the visits would not be counted.

Handlers that return different types in different branches return `Response` (call `.into_response()` on each branch) or `impl IntoResponse` (if every branch has the same type).

## Errors as responses

One error enum, one `IntoResponse` implementation, and every handler can use `?`:

```rust
pub enum AppError { NotFound(String), Conflict(String), Invalid(String), Rejected(StatusCode, String), Unauthorized }

impl IntoResponse for AppError {
    fn into_response(self) -> Response {
        let (status, message) = match self { ... };
        (status, Json(json!({ "error": message }))).into_response()
    }
}
```

axum's own rejections (bad JSON, bad query) answer in plain text. To keep the API's errors uniform, derive an extractor that wraps `Json` and converts its rejection into `AppError`:

```rust
#[derive(FromRequest)]
#[from_request(via(axum::Json), rejection(AppError))]
pub struct AppJson<T>(pub T);

impl From<JsonRejection> for AppError {
    fn from(r: JsonRejection) -> Self { AppError::Rejected(r.status(), r.body_text()) }
}
```

```console
$ curl -si -X POST localhost:8080/api/links -H 'content-type: application/json' -d '{"url": '
HTTP/1.1 400 Bad Request
content-type: application/json

{"error":"Failed to parse the request body as JSON: url: EOF while parsing a value at line 1 column 8"}
```

Status codes to get right:

| Code | When |
|------|------|
| 400 | malformed syntax |
| 401 | not authenticated, with a `WWW-Authenticate` header |
| 403 | authenticated, but not allowed |
| 404 | no such resource |
| 409 | conflicts with existing state |
| 413 | body too large |
| 415 | wrong content type |
| 422 | well-formed, but invalid |

## State

```rust
#[derive(Clone)]
pub struct AppState(Arc<Inner>);
pub struct Inner { pub store: RwLock<Store>, pub admin_token: String }
```

The state is cloned for every request, so keep it an `Arc`. A `std::sync::RwLock` is right as long as no guard is held across an `.await`. For a database, the state holds a connection pool instead.

## Middleware

**Your own**, as an async function with `from_fn` (or `from_fn_with_state`):

```rust
pub async fn require_admin(State(state): State<AppState>, request: Request, next: Next) -> Response {
    let token = request.headers().get(header::AUTHORIZATION)
        .and_then(|v| v.to_str().ok()).and_then(|v| v.strip_prefix("Bearer "));
    if token != Some(state.admin_token.as_str()) {
        return AppError::Unauthorized.into_response();      // short-circuit: the handler never runs
    }
    next.run(request).await
}
```

**Where it applies:**

- `Router::layer(l)` wraps every route registered **before** it, and the fallback.
- `route_layer(l)` wraps only the matched routes, so a 404 does not go through it.
- On a `MethodRouter`, `route_layer` wraps the methods registered before it. In the exercise only `DELETE` needs the token:

  ```rust
  .route("/links/{slug}", get(routes::show).merge(
      delete(routes::delete).route_layer(from_fn_with_state(state.clone(), middleware::require_admin))))
  ```

**Order.** Each `.layer()` wraps everything before it, so the **last** added runs **first** on the request, and last on the response:

```rust
.layer(DefaultBodyLimit::max(16 * 1024))                 // innermost
.layer(from_fn(middleware::response_time))
.layer(TimeoutLayer::with_status_code(StatusCode::REQUEST_TIMEOUT, Duration::from_secs(10)))
.layer(PropagateRequestIdLayer::x_request_id())          // copies the id to the response
.layer(TraceLayer::new_for_http().make_span_with(...))   // logs with the id in the span
.layer(SetRequestIdLayer::x_request_id(Counter::default()))   // outermost: sets the id first
```

`SetRequestIdLayer` must run before `TraceLayer`, so that the span can include the id, so it is added after it. A client-supplied `x-request-id` is kept, which lets one id follow a request through several services.

The trace layer gives one log line per request, inside a span with the method, path and id:

```
INFO request{id="1" method=POST path=/api/links}: tower_http::trace::on_response: finished processing request latency=375 μs status=201
INFO request{id="3" method=DELETE path=/api/links/rust}: tower_http::trace::on_response: finished processing request latency=131 μs status=401
```

Implementing a tower trait yourself is ordinary Rust. The request ids here come from a counter:

```rust
impl MakeRequestId for Counter {
    fn make_request_id<B>(&mut self, _: &Request<B>) -> Option<RequestId> {
        Some(RequestId::new(HeaderValue::from(self.0.fetch_add(1, Ordering::Relaxed) + 1)))
    }
}
```

## Testing without a network

`Router` implements `Service`, so `tower::ServiceExt::oneshot` sends it one request:

```rust
let response = app.clone().oneshot(
    Request::builder().method("POST").uri("/api/links")
        .header("content-type", "application/json")
        .body(Body::from(r#"{"url": "https://www.rust-lang.org"}"#))?,
).await?;
assert_eq!(response.status(), StatusCode::CREATED);
let body = response.into_body().collect().await?.to_bytes();     // http_body_util::BodyExt
```

These tests are fast, deterministic, and exercise the routing, the extractors, the middleware and the error handling, everything but the socket. Add one test over a real `TcpListener` on port 0, to check that the server really speaks HTTP.

## Debugging tips

- `curl -si` shows status and headers, and `-v` the whole exchange. `curl -s ... | jq` pretty-prints JSON.
- `RUST_LOG=tower_http=debug,axum=debug` logs every request as it starts and ends, and axum's rejections with their reasons.
- **A handler that does not compile** ("the trait bound `fn(...) {handler}: Handler<_, _>` is not satisfied") usually means:
  - an argument that is not an extractor;
  - the body extractor not last;
  - a return type that is not `IntoResponse`;
  - a future that is not `Send` (a `std::sync` guard held across an `.await`).

  Add `#[axum::debug_handler]` above the handler for a precise error message.
- **The request id** in a response header and in the logs connects a user's bug report to the server's log lines.

## Common pitfalls

- Ignoring unknown JSON fields: a typo in a field name silently uses the default.
- Returning 200 with `{"error": ...}`: clients and proxies rely on the status code.
- Permanent redirects for things that may change.
- No body size limit (axum's default is 2 MB; set what your API needs).
- Secrets compared with `==`: the comparison can return early at the first difference, and leak through timing (exercise 18).
- Blocking work in handlers: use `spawn_blocking` for CPU-heavy or blocking calls.

## Further reading

- axum documentation (docs.rs/axum): routing, extractors, middleware, error handling
- tower-http documentation: `trace`, `request_id`, `timeout`
- *HTTP semantics*, RFC 9110 (status codes, methods)
- MDN Web Docs: HTTP response status codes
