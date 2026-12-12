# 16 · Exercise: `shorty`, a URL shortener API

## Dependencies

- Rust ≥ 1.85 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- The crates `axum` 0.8 (feature `macros`), `tokio`, `tower-http` 0.6 (features `trace`, `request-id`, `timeout`, `util`), `serde`, `serde_json`, `tracing`, `tracing-subscriber`; for the tests, `tower` (feature `util`) and `http-body-util` (Cargo downloads them)
- `curl` (and optionally `jq`): `sudo apt install curl jq`

## Goal

Build a URL shortener with a JSON API: create short links, list them, look one up with its visit count, delete it (admin only), and redirect visitors. Every error is JSON with the right status code. Every request is logged with an id and a latency. The whole API is tested without opening a socket.

## The API

| Method and path | Body or query | Success | Errors |
|-----------------|---------------|---------|--------|
| `POST /api/links` | `{"url": "https://...", "slug": "optional"}` | 201, `Location`, the link | 400, 413, 415, 422, 409 (slug taken) |
| `GET /api/links` | `?offset=0&limit=20` (1–100) | 200 `{items, total, offset, limit}` | 400, 422 |
| `GET /api/links/{slug}` | | 200 `{slug, url, hits}` | 404 |
| `DELETE /api/links/{slug}` | `Authorization: Bearer TOKEN` | 204 | 401 (+ `WWW-Authenticate`), 404 |
| `GET /{slug}` | | 307 to the URL; counts a hit | 404 |
| `GET /health` | | 200 `ok` | |

Errors are `{"error": "message"}`. Unknown routes are a JSON 404, and a wrong method is a 405 with `Allow`.

## Requirements

1. **The store**: links in a `HashMap` behind a `RwLock` in the shared state.
   - Without a slug, one is generated (base 36 of a counter), and it must not collide with a chosen one.
   - Listing is in creation order.
2. **Validation**:
   - the URL must be `http://` or `https://`, at most 2048 characters, with no whitespace;
   - a chosen slug is 3–32 characters of `[a-z0-9-]`, and not `api` or `health`;
   - unknown JSON fields are an error (`deny_unknown_fields`).
3. **`AppError`** with `IntoResponse`. `AppJson<T>` and `AppQuery<T>` extractors (`#[derive(FromRequest)]` / `FromRequestParts`) turn axum's rejections into JSON errors that keep the right status.
4. **Middleware**:
   - bearer-token authentication on `DELETE` only, written with `from_fn_with_state`; `GET` on the same path stays public;
   - an `x-response-time` header, written with `from_fn`;
   - tower-http: `SetRequestIdLayer` (implement `MakeRequestId` with a counter) and `PropagateRequestIdLayer`, `TraceLayer` with a span carrying id, method and path, logging each response at INFO with its latency, `TimeoutLayer` (10 s), and `DefaultBodyLimit` (16 KiB).
5. **`shorty [ADDR]`** reads the admin token from `SHORTY_TOKEN`, and shuts down gracefully on Ctrl-C.
6. **Tests with `oneshot`** cover:
   - create, redirect three times, see `hits: 3`;
   - generated slugs and pagination; bad `limit` values;
   - each validation error, and a conflict;
   - bad JSON, an unknown field, a missing content type, an oversized body;
   - deletion without, with a wrong, and with the right token;
   - request ids (generated and propagated), the response-time header, the JSON 404 and the 405 with `Allow`.

   Add one test that sends raw HTTP/1.1 over a real socket on port 0.

## Example

```console
$ SHORTY_TOKEN=s3cret cargo run -q &
INFO shorty: listening on http://127.0.0.1:8080
$ curl -s -X POST localhost:8080/api/links -H 'content-type: application/json' \
       -d '{"url": "https://www.rust-lang.org", "slug": "rust"}'
{"slug":"rust","url":"https://www.rust-lang.org","hits":0}
$ curl -si localhost:8080/rust | head -2
HTTP/1.1 307 Temporary Redirect
location: https://www.rust-lang.org
$ curl -s 'localhost:8080/api/links?limit=5'
{"items":[{"slug":"rust","url":"https://www.rust-lang.org","hits":1}],"total":1,"offset":0,"limit":5}
$ curl -s -X POST localhost:8080/api/links -H 'content-type: application/json' -d '{"url": "ftp://x"}'
{"error":"not an http(s) URL: \"ftp://x\""}
$ curl -si -X DELETE localhost:8080/api/links/rust | head -1
HTTP/1.1 401 Unauthorized
$ curl -si -X DELETE -H 'authorization: Bearer s3cret' localhost:8080/api/links/rust | head -1
HTTP/1.1 204 No Content
```

The server logs one line per request:

```
INFO request{id="1" method=POST path=/api/links}: tower_http::trace::on_response: finished processing request latency=375 μs status=201
```

## Questions

1. Swap the order of `SetRequestIdLayer` and `TraceLayer`. What does the span show now, and why?
2. Move the auth `route_layer` so that it wraps `get(routes::show)` too. Which test fails? Then use `.layer()` on the whole `/api` router instead: what happens to the 404 for unknown API paths, and to `POST /api/links`?
3. Without `deny_unknown_fields`, what does `{"URL": "https://x.example"}` produce? And `{"url": "https://x.example", "slugg": "mine"}`? Which is worse?
4. Why is `redirect` a 307 and not a 308? What would happen to the hit counts?
5. Remove `AppJson` and use `Json` directly. Which tests fail, and what do the error bodies look like?
6. Two clients create links at the same moment without a slug. Can they get the same one? What makes it safe, and what would have to change with a database instead of the `RwLock`?

## Stretch goals

- Expiring links: an optional `expires_in` (seconds), after which the redirect is a 410 Gone.
- Persist the links to a JSON file on every write (exercise 17), and load it on start.
- Rate limiting per client IP for `POST`, with the `ConnectInfo<SocketAddr>` extractor and a token bucket, answered with 429 and `Retry-After`.
- Serve it over TLS with `axum-server` and rustls (exercise 19).
