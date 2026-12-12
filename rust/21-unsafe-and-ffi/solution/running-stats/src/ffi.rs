//! ...and its C interface. `include/running_stats.h` is generated from this
//! file by cbindgen, doc comments included: see `regenerate.sh`.
//!
//! Conventions, the same for every function:
//!
//! - whoever receives a pointer from us gives it back to the function that
//!   frees it, never to `free`;
//! - errors are return values, with a message in `rs_last_error`;
//! - a panic never leaves this module.

use std::cell::RefCell;
use std::ffi::{CString, c_char};
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::ptr;
use std::slice;

use crate::Stats;

/// The result of every function that can fail.
#[repr(C)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RsStatus {
    Ok = 0,
    /// A required pointer was NULL.
    Null = 1,
    /// Not enough values for this result.
    Empty = 2,
    /// Invalid data: see rs_last_error.
    Invalid = 3,
}

/// A copy of the results.
#[repr(C)]
#[derive(Debug, Clone, Copy)]
pub struct RsSummary {
    pub count: u64,
    pub mean: f64,
    /// NaN with fewer than two values.
    pub variance: f64,
    pub min: f64,
    pub max: f64,
}

thread_local! {
    static LAST_ERROR: RefCell<CString> = RefCell::default();
}

fn fail(status: RsStatus, message: &str) -> RsStatus {
    // Null bytes cannot be part of a C string.
    let message = CString::new(message.replace('\0', "?")).expect("no null bytes left");
    LAST_ERROR.set(message);
    status
}

/// Turns a panic into an error: unwinding into C would abort the process.
fn guard(f: impl FnOnce() -> RsStatus) -> RsStatus {
    catch_unwind(AssertUnwindSafe(f)).unwrap_or_else(|payload| {
        let message = payload
            .downcast_ref::<String>()
            .map(String::as_str)
            .or_else(|| payload.downcast_ref::<&str>().copied())
            .unwrap_or("panic");
        fail(RsStatus::Invalid, message)
    })
}

/// The message of the last error in this thread. Valid until the next error
/// in the same thread; do not free it.
#[unsafe(no_mangle)]
pub extern "C" fn rs_last_error() -> *const c_char {
    LAST_ERROR.with_borrow(|e| e.as_ptr())
}

/// Creates an empty accumulator. Release it with rs_free.
#[unsafe(no_mangle)]
pub extern "C" fn rs_new() -> *mut Stats {
    Box::into_raw(Box::default())
}

/// Releases an accumulator. NULL is allowed.
///
/// # Safety
///
/// `stats` must come from rs_new, and not be used again.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_free(stats: *mut Stats) {
    if !stats.is_null() {
        // SAFETY: from Box::into_raw in rs_new, according to the caller.
        drop(unsafe { Box::from_raw(stats) });
    }
}

/// Adds `len` values. If one is not finite, returns RS_STATUS_INVALID, and
/// the ones before it have been added.
///
/// # Safety
///
/// `stats` must come from rs_new, and `values` must point to `len` doubles
/// (or be NULL if `len` is 0). No other thread may be using `stats`.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_push(stats: *mut Stats, values: *const f64, len: usize) -> RsStatus {
    // SAFETY: valid or NULL, and not shared, according to the caller.
    let Some(stats) = (unsafe { stats.as_mut() }) else {
        return fail(RsStatus::Null, "stats is NULL");
    };
    if len == 0 {
        return RsStatus::Ok;
    }
    if values.is_null() {
        return fail(RsStatus::Null, "values is NULL");
    }
    // SAFETY: `len` readable doubles, according to the caller. A slice may
    // not be made from NULL, even with length 0: hence the checks.
    let values = unsafe { slice::from_raw_parts(values, len) };
    guard(|| {
        values.iter().for_each(|&x| stats.push(x));
        RsStatus::Ok
    })
}

/// Writes the results to `out`, unless there are no values.
///
/// # Safety
///
/// `stats` must come from rs_new, and `out` must be valid for writing.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_summary(stats: *const Stats, out: *mut RsSummary) -> RsStatus {
    // SAFETY: valid or NULL, according to the caller.
    let Some(stats) = (unsafe { stats.as_ref() }) else {
        return fail(RsStatus::Null, "stats is NULL");
    };
    if out.is_null() {
        return fail(RsStatus::Null, "out is NULL");
    }
    let (Some(mean), Some((min, max))) = (stats.mean(), stats.range()) else {
        return fail(RsStatus::Empty, "no values");
    };
    let variance = stats.variance().unwrap_or(f64::NAN);
    // SAFETY: not NULL, and writable according to the caller. `write` does
    // not read the old contents, which C may not have initialized.
    unsafe {
        out.write(RsSummary {
            count: stats.count(),
            mean,
            variance,
            min,
            max,
        })
    };
    RsStatus::Ok
}

/// The results as text, or NULL if `stats` is NULL. Release it with
/// rs_string_free.
///
/// # Safety
///
/// `stats` must come from rs_new.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_describe(stats: *const Stats) -> *mut c_char {
    // SAFETY: valid or NULL, according to the caller.
    let Some(stats) = (unsafe { stats.as_ref() }) else {
        fail(RsStatus::Null, "stats is NULL");
        return ptr::null_mut();
    };
    let text = match (stats.mean(), stats.variance()) {
        (Some(mean), Some(variance)) => format!(
            "n={} mean={mean:.3} sd={:.3}",
            stats.count(),
            variance.sqrt()
        ),
        (Some(mean), None) => format!("n=1 mean={mean:.3}"),
        _ => "n=0".into(),
    };
    CString::new(text).expect("no null bytes").into_raw()
}

/// Releases a string from rs_describe. NULL is allowed.
///
/// # Safety
///
/// `text` must come from rs_describe, and not be used again.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn rs_string_free(text: *mut c_char) {
    if !text.is_null() {
        // SAFETY: from CString::into_raw in rs_describe.
        drop(unsafe { CString::from_raw(text) });
    }
}
