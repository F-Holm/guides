//! A safe interface to the C parser in `csv-sys`.
//!
//! ```
//! let rows = csv::parse("name,city\nAna,\"Paris, France\"\n", b',').unwrap();
//! assert_eq!(rows[1], ["Ana", "Paris, France"]);
//! ```

use std::any::Any;
use std::ffi::{CStr, c_char, c_int, c_void};
use std::fmt;
use std::ops::ControlFlow;
use std::panic::{AssertUnwindSafe, catch_unwind, resume_unwind};
use std::ptr::NonNull;
use std::slice;

use csv_sys::{csv_feed, csv_finish, csv_free, csv_new, csv_parser, csv_status, csv_strerror};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Error {
    Memory,
    /// A misplaced or unclosed quote.
    Quote,
    /// The callback returned `Break`.
    Stopped,
    /// A status that this version of the bindings does not know.
    Unknown(u32),
}

impl Error {
    fn check(status: csv_status) -> Result<(), Error> {
        match status {
            csv_status::CSV_OK => Ok(()),
            csv_status::CSV_ERR_MEMORY => Err(Error::Memory),
            csv_status::CSV_ERR_QUOTE => Err(Error::Quote),
            csv_status::CSV_ERR_STOPPED => Err(Error::Stopped),
            csv_status(other) => Err(Error::Unknown(other)),
        }
    }
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let status = match self {
            Error::Memory => csv_status::CSV_ERR_MEMORY,
            Error::Quote => csv_status::CSV_ERR_QUOTE,
            Error::Stopped => csv_status::CSV_ERR_STOPPED,
            Error::Unknown(n) => csv_status(*n),
        };
        // SAFETY: csv_strerror accepts any value, and returns a static,
        // null-terminated string.
        let text = unsafe { CStr::from_ptr(csv_strerror(status)) };
        f.write_str(&text.to_string_lossy())
    }
}

impl std::error::Error for Error {}

/// One row, valid only during the callback.
pub struct Row<'a> {
    text: &'a [u8],
    /// Where each field ends in `text`.
    ends: &'a [usize],
}

impl<'a> Row<'a> {
    pub fn fields(&self) -> impl ExactSizeIterator<Item = &'a [u8]> {
        let (text, ends) = (self.text, self.ends);
        (0..ends.len()).map(move |i| &text[if i == 0 { 0 } else { ends[i - 1] }..ends[i]])
    }
}

/// What the C callbacks receive as `user`.
struct State<F> {
    on_row: F,
    text: Vec<u8>,
    ends: Vec<usize>,
    /// A panic caught in a callback, to continue once C has returned.
    panic: Option<Box<dyn Any + Send>>,
}

/// A streaming parser that calls `on_row` for each row.
pub struct Reader<F: FnMut(Row<'_>) -> ControlFlow<()>> {
    parser: NonNull<csv_parser>,
    /// From `Box::into_raw`. It stays a raw pointer because C holds a copy:
    /// a `Box` claims to be the only way to reach its contents.
    state: *mut State<F>,
}

const CONTINUE: c_int = 0;
const STOP: c_int = 1;

/// Runs `f` on the state. Unwinding out of an `extern "C"` function aborts
/// the process, so a panic is kept for later.
///
/// # Safety
///
/// `user` must come from `Reader::new::<F>`, and nothing else may be using
/// the state.
unsafe fn with_state<F>(user: *mut c_void, f: impl FnOnce(&mut State<F>) -> c_int) -> c_int {
    // SAFETY: guaranteed by the caller.
    let state = unsafe { &mut *user.cast::<State<F>>() };
    match catch_unwind(AssertUnwindSafe(|| f(state))) {
        Ok(code) => code,
        Err(payload) => {
            state.panic = Some(payload);
            STOP
        }
    }
}

unsafe extern "C" fn field<F: FnMut(Row<'_>) -> ControlFlow<()>>(
    user: *mut c_void,
    data: *const c_char,
    len: usize,
) -> c_int {
    // SAFETY: the library passes back the pointer from csv_new, during a
    // call to csv_feed or csv_finish. Our methods do not touch the state
    // while those run.
    unsafe {
        with_state::<F>(user, |state| {
            // SAFETY: csv.h promises `len` valid bytes, and never NULL.
            state
                .text
                .extend_from_slice(slice::from_raw_parts(data.cast(), len));
            state.ends.push(state.text.len());
            CONTINUE
        })
    }
}

unsafe extern "C" fn row<F: FnMut(Row<'_>) -> ControlFlow<()>>(
    user: *mut c_void,
    _row: usize,
) -> c_int {
    // SAFETY: as in `field`.
    unsafe {
        with_state::<F>(user, |state| {
            let flow = (state.on_row)(Row {
                text: &state.text,
                ends: &state.ends,
            });
            state.text.clear();
            state.ends.clear();
            if flow.is_break() { STOP } else { CONTINUE }
        })
    }
}

impl<F: FnMut(Row<'_>) -> ControlFlow<()>> Reader<F> {
    pub fn new(separator: u8, on_row: F) -> Result<Reader<F>, Error> {
        let state = Box::into_raw(Box::new(State {
            on_row,
            text: Vec::new(),
            ends: Vec::new(),
            panic: None,
        }));
        // SAFETY: the callbacks have the types that csv.h declares, and are
        // instantiated for the same F as `state`, which lives until `drop`.
        let parser = unsafe {
            csv_new(
                separator as c_char,
                Some(field::<F>),
                Some(row::<F>),
                state.cast(),
            )
        };
        match NonNull::new(parser) {
            Some(parser) => Ok(Reader { parser, state }),
            None => {
                // SAFETY: from into_raw above, and C did not keep it.
                drop(unsafe { Box::from_raw(state) });
                Err(Error::Memory)
            }
        }
    }

    /// Feeds the next piece of the input. It may end in the middle of a
    /// field, or of a UTF-8 character.
    pub fn feed(&mut self, data: &[u8]) -> Result<(), Error> {
        // SAFETY: the parser is valid until `drop`, and the pointer and the
        // length describe `data`, which C only reads during the call.
        let status = unsafe { csv_feed(self.parser.as_ptr(), data.as_ptr().cast(), data.len()) };
        self.after_call(status)
    }

    /// Ends the input, which may lack the final newline.
    pub fn finish(mut self) -> Result<(), Error> {
        // SAFETY: the parser is valid until `drop`, at the end of this call.
        let status = unsafe { csv_finish(self.parser.as_ptr()) };
        self.after_call(status)
    }

    fn after_call(&mut self, status: csv_status) -> Result<(), Error> {
        // SAFETY: C has returned, so nothing else is using the state.
        if let Some(payload) = unsafe { (*self.state).panic.take() } {
            resume_unwind(payload);
        }
        Error::check(status)
    }
}

impl<F: FnMut(Row<'_>) -> ControlFlow<()>> Drop for Reader<F> {
    fn drop(&mut self) {
        // SAFETY: both were created in `new`, and are released only here.
        // The parser goes first: it has a pointer to the state.
        unsafe {
            csv_free(self.parser.as_ptr());
            drop(Box::from_raw(self.state));
        }
    }
}

/// Parses a whole text.
pub fn parse(text: &str, separator: u8) -> Result<Vec<Vec<String>>, Error> {
    let mut rows = Vec::new();
    let mut reader = Reader::new(separator, |row| {
        rows.push(
            row.fields()
                .map(|f| String::from_utf8_lossy(f).into_owned())
                .collect(),
        );
        ControlFlow::Continue(())
    })?;
    reader.feed(text.as_bytes())?;
    reader.finish()?;
    Ok(rows)
}
