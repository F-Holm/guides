//! The handlers. Each is an async function whose arguments are extractors
//! (taken from the request) and whose return value implements
//! `IntoResponse`.

use axum::Json;
use axum::extract::{FromRequest, FromRequestParts, Path, State};
use axum::http::{StatusCode, Uri, header};
use axum::response::{IntoResponse, Redirect};
use serde::{Deserialize, Serialize};

use crate::AppState;
use crate::error::AppError;
use crate::store::Link;

/// `Json`, but with our error type when the body is not valid JSON or does
/// not match `T`.
#[derive(FromRequest)]
#[from_request(via(axum::Json), rejection(AppError))]
pub struct AppJson<T>(pub T);

/// `Query`, with our error type.
#[derive(FromRequestParts)]
#[from_request(via(axum::extract::Query), rejection(AppError))]
pub struct AppQuery<T>(pub T);

#[derive(Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct NewLink {
    pub url: String,
    pub slug: Option<String>,
}

#[derive(Debug, Deserialize)]
pub struct ListQuery {
    #[serde(default)]
    pub offset: usize,
    #[serde(default = "default_limit")]
    pub limit: usize,
}

fn default_limit() -> usize {
    20
}

#[derive(Debug, Serialize)]
pub struct Page {
    pub items: Vec<Link>,
    pub total: usize,
    pub offset: usize,
    pub limit: usize,
}

fn validate(new: &NewLink) -> Result<(), AppError> {
    let scheme_ok = new.url.starts_with("http://") || new.url.starts_with("https://");
    if !scheme_ok || new.url.len() > 2048 || new.url.chars().any(char::is_whitespace) {
        return Err(AppError::Invalid(format!(
            "not an http(s) URL: {:?}",
            new.url
        )));
    }
    if let Some(slug) = &new.slug {
        let ok = (3..=32).contains(&slug.len())
            && slug
                .bytes()
                .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-');
        // Reserved: they would hide the API's own routes.
        if !ok || matches!(slug.as_str(), "api" | "health") {
            return Err(AppError::Invalid(format!(
                "invalid slug {slug:?}: 3-32 of [a-z0-9-]"
            )));
        }
    }
    Ok(())
}

pub async fn create(
    State(state): State<AppState>,
    AppJson(new): AppJson<NewLink>,
) -> Result<impl IntoResponse, AppError> {
    validate(&new)?;
    let link = state
        .store
        .write()
        .unwrap()
        .insert(new.url, new.slug)
        .map_err(|slug| AppError::Conflict(format!("slug {slug:?} is taken")))?;
    let location = format!("/api/links/{}", link.slug);
    Ok((
        StatusCode::CREATED,
        [(header::LOCATION, location)],
        Json(link),
    ))
}

pub async fn list(
    State(state): State<AppState>,
    AppQuery(q): AppQuery<ListQuery>,
) -> Result<Json<Page>, AppError> {
    if q.limit == 0 || q.limit > 100 {
        return Err(AppError::Invalid("limit must be between 1 and 100".into()));
    }
    let (items, total) = state.store.read().unwrap().page(q.offset, q.limit);
    Ok(Json(Page {
        items,
        total,
        offset: q.offset,
        limit: q.limit,
    }))
}

pub async fn show(
    State(state): State<AppState>,
    Path(slug): Path<String>,
) -> Result<Json<Link>, AppError> {
    let store = state.store.read().unwrap();
    let link = store
        .get(&slug)
        .ok_or_else(|| AppError::NotFound(format!("no link {slug:?}")))?;
    Ok(Json(link.clone()))
}

pub async fn delete(
    State(state): State<AppState>,
    Path(slug): Path<String>,
) -> Result<StatusCode, AppError> {
    match state.store.write().unwrap().remove(&slug) {
        Some(_) => Ok(StatusCode::NO_CONTENT),
        None => Err(AppError::NotFound(format!("no link {slug:?}"))),
    }
}

/// 307 Temporary Redirect: browsers do not cache it, so every visit comes
/// back here and is counted. A 308 (permanent) would be cached.
pub async fn redirect(
    State(state): State<AppState>,
    Path(slug): Path<String>,
) -> Result<Redirect, AppError> {
    let url = state
        .store
        .write()
        .unwrap()
        .hit(&slug)
        .ok_or_else(|| AppError::NotFound(format!("no link {slug:?}")))?;
    Ok(Redirect::temporary(&url))
}

pub async fn not_found(uri: Uri) -> AppError {
    AppError::NotFound(format!("no route for {}", uri.path()))
}
