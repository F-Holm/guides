//! Middleware: functions (or tower layers) that run around the handlers.

use std::sync::Arc;
use std::sync::atomic::{AtomicU64, Ordering};
use std::time::Instant;

use axum::extract::{Request, State};
use axum::http::{HeaderValue, header};
use axum::middleware::Next;
use axum::response::{IntoResponse, Response};
use tower_http::request_id::{MakeRequestId, RequestId};
use tracing::Span;

use crate::AppState;
use crate::error::AppError;

/// Requires `Authorization: Bearer <admin token>`, or answers 401.
pub async fn require_admin(
    State(state): State<AppState>,
    request: Request,
    next: Next,
) -> Response {
    let token = request
        .headers()
        .get(header::AUTHORIZATION)
        .and_then(|v| v.to_str().ok())
        .and_then(|v| v.strip_prefix("Bearer "));
    // A real service would compare in constant time (exercise 18).
    if token != Some(state.admin_token.as_str()) {
        return AppError::Unauthorized.into_response();
    }
    next.run(request).await
}

/// Adds `x-response-time: 0.123 ms` to every response.
pub async fn response_time(request: Request, next: Next) -> Response {
    let start = Instant::now();
    let mut response = next.run(request).await;
    let ms = start.elapsed().as_secs_f64() * 1000.0;
    if let Ok(v) = HeaderValue::from_str(&format!("{ms:.3} ms")) {
        response.headers_mut().insert("x-response-time", v);
    }
    response
}

/// Request ids: 1, 2, 3... (a real service would use UUIDs, which stay
/// unique across restarts and instances).
#[derive(Clone, Default)]
pub struct Counter(Arc<AtomicU64>);

impl MakeRequestId for Counter {
    fn make_request_id<B>(&mut self, _request: &axum::http::Request<B>) -> Option<RequestId> {
        let id = self.0.fetch_add(1, Ordering::Relaxed) + 1;
        Some(RequestId::new(HeaderValue::from(id)))
    }
}

/// The tracing span for each request: method, path and request id, so that
/// every log line inside a handler carries them.
pub fn span_for_request(request: &axum::http::Request<axum::body::Body>) -> Span {
    let id = request
        .headers()
        .get("x-request-id")
        .and_then(|v| v.to_str().ok())
        .unwrap_or("-");
    tracing::info_span!("request", id, method = %request.method(), path = %request.uri().path())
}
