//! shorty: a URL shortener with a JSON API, built on axum.
//!
//! ```text
//! POST   /api/links          {"url": "...", "slug": "optional"}   -> 201 + Location
//! GET    /api/links?limit=&offset=                                -> 200 {items, total}
//! GET    /api/links/{slug}                                        -> 200 link with hits
//! DELETE /api/links/{slug}   (Authorization: Bearer TOKEN)        -> 204
//! GET    /{slug}                                                  -> 307 to the URL
//! GET    /health                                                  -> 200 "ok"
//! ```

pub mod error;
pub mod middleware;
pub mod routes;
pub mod store;

use std::sync::{Arc, RwLock};
use std::time::Duration;

use axum::Router;
use axum::extract::DefaultBodyLimit;
use axum::http::StatusCode;
use axum::routing::{delete, get};
use tower_http::LatencyUnit;
use tower_http::request_id::{PropagateRequestIdLayer, SetRequestIdLayer};
use tower_http::timeout::TimeoutLayer;
use tower_http::trace::{DefaultOnResponse, TraceLayer};
use tracing::Level;

use crate::store::Store;

/// The state every handler can extract with `State<AppState>`. Cloned for
/// each request, so it is an `Arc` around the real data.
#[derive(Clone)]
pub struct AppState(Arc<Inner>);

pub struct Inner {
    pub store: RwLock<Store>,
    pub admin_token: String,
}

impl AppState {
    pub fn new(admin_token: impl Into<String>) -> AppState {
        AppState(Arc::new(Inner {
            store: RwLock::new(Store::default()),
            admin_token: admin_token.into(),
        }))
    }
}

impl std::ops::Deref for AppState {
    type Target = Inner;
    fn deref(&self) -> &Inner {
        &self.0
    }
}

/// The whole application, as a `Router` ready to serve (or to test with
/// `tower::ServiceExt::oneshot`, without any network).
pub fn app(state: AppState) -> Router {
    let api = Router::new()
        .route("/links", get(routes::list).post(routes::create))
        .route(
            "/links/{slug}",
            // Only DELETE needs the admin token: route_layer wraps the
            // routes registered before it, so it goes on DELETE alone,
            // which is then merged with GET.
            get(routes::show).merge(delete(routes::delete).route_layer(
                axum::middleware::from_fn_with_state(state.clone(), middleware::require_admin),
            )),
        );
    Router::new()
        .route("/health", get(|| async { "ok" }))
        .route("/{slug}", get(routes::redirect))
        .nest("/api", api)
        .fallback(routes::not_found)
        .with_state(state)
        // Layers wrap everything above them; the last added runs first.
        .layer(DefaultBodyLimit::max(16 * 1024))
        .layer(axum::middleware::from_fn(middleware::response_time))
        .layer(TimeoutLayer::with_status_code(
            StatusCode::REQUEST_TIMEOUT,
            Duration::from_secs(10),
        ))
        .layer(PropagateRequestIdLayer::x_request_id())
        .layer(
            TraceLayer::new_for_http()
                .make_span_with(middleware::span_for_request)
                // One INFO line per response, with status and latency.
                .on_response(
                    DefaultOnResponse::new()
                        .level(Level::INFO)
                        .latency_unit(LatencyUnit::Micros),
                ),
        )
        .layer(SetRequestIdLayer::x_request_id(
            middleware::Counter::default(),
        ))
}
