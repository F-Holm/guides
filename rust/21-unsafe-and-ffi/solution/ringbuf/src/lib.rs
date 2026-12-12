//! A bounded queue on manually managed memory, with a safe interface.
//!
//! The invariants that every unsafe block below relies on:
//!
//! 1. `ptr` points to an allocation for `cap` values of `T` (or is dangling
//!    but aligned, if `T` has size zero).
//! 2. `head < cap` and `len <= cap`.
//! 3. The `len` slots starting at `head`, wrapping around, are initialized.
//!    The others are not.
//!
//! They hold between any two calls because the fields are private: no code
//! outside this module can break them.

use std::alloc::{self, Layout};
use std::marker::PhantomData;
use std::mem;
use std::ptr::NonNull;

pub struct RingBuf<T> {
    ptr: NonNull<T>,
    cap: usize,
    head: usize,
    len: usize,
    /// We own values of type `T` and drop them.
    _owns: PhantomData<T>,
}

// SAFETY: a RingBuf owns its values, as a Vec does. Nothing else points to
// them, so sending it sends only the values...
unsafe impl<T: Send> Send for RingBuf<T> {}
// SAFETY: ...and sharing it gives only shared access to them.
unsafe impl<T: Sync> Sync for RingBuf<T> {}

impl<T> RingBuf<T> {
    /// # Panics
    ///
    /// If `capacity` is zero, or too large to allocate.
    pub fn new(capacity: usize) -> RingBuf<T> {
        assert!(capacity > 0, "the capacity must be positive");
        let layout = Layout::array::<T>(capacity).expect("capacity overflow");
        let ptr = if layout.size() == 0 {
            NonNull::dangling()
        } else {
            // SAFETY: the layout's size is not zero.
            let raw = unsafe { alloc::alloc(layout) };
            NonNull::new(raw.cast::<T>()).unwrap_or_else(|| alloc::handle_alloc_error(layout))
        };
        RingBuf {
            ptr,
            cap: capacity,
            head: 0,
            len: 0,
            _owns: PhantomData,
        }
    }

    pub fn len(&self) -> usize {
        self.len
    }

    pub fn is_empty(&self) -> bool {
        self.len == 0
    }

    pub fn capacity(&self) -> usize {
        self.cap
    }

    /// The slot of the element at logical position `i`, for `i <= len`.
    fn slot(&self, i: usize) -> *mut T {
        debug_assert!(i < self.cap);
        // Not `(head + i) % cap`: for zero-sized types, cap can be huge and
        // the sum could overflow.
        let until_end = self.cap - self.head;
        let index = if i < until_end {
            self.head + i
        } else {
            i - until_end
        };
        // SAFETY: index < cap, so this stays inside the allocation.
        unsafe { self.ptr.as_ptr().add(index) }
    }

    /// Adds a value at the back, or gives it back if the queue is full.
    pub fn push(&mut self, value: T) -> Result<(), T> {
        if self.len == self.cap {
            return Err(value);
        }
        let slot = self.slot(self.len);
        // SAFETY: the slot after the last one is inside the allocation and
        // uninitialized, so there is no old value to drop. `write` does not
        // drop it, as `*slot = value` would.
        unsafe { slot.write(value) };
        self.len += 1;
        Ok(())
    }

    /// Takes the value at the front.
    pub fn pop(&mut self) -> Option<T> {
        if self.len == 0 {
            return None;
        }
        let slot = self.slot(0);
        self.head = if self.head + 1 == self.cap {
            0
        } else {
            self.head + 1
        };
        self.len -= 1;
        // SAFETY: the slot was initialized, and it is now outside the
        // initialized range, so the value is not read or dropped twice.
        Some(unsafe { slot.read() })
    }

    pub fn get(&self, i: usize) -> Option<&T> {
        // SAFETY: i < len, so the slot is initialized. The reference borrows
        // `self`, so nobody can modify the queue while it exists.
        (i < self.len).then(|| unsafe { &*self.slot(i) })
    }

    pub fn get_mut(&mut self, i: usize) -> Option<&mut T> {
        // SAFETY: as in `get`, with exclusive access from `&mut self`.
        (i < self.len).then(|| unsafe { &mut *self.slot(i) })
    }

    pub fn iter(&self) -> impl ExactSizeIterator<Item = &T> {
        // No unsafe needed: build on what is already safe.
        (0..self.len).map(|i| self.get(i).expect("i < len"))
    }

    pub fn clear(&mut self) {
        while self.pop().is_some() {}
    }
}

impl<T> Drop for RingBuf<T> {
    fn drop(&mut self) {
        if mem::needs_drop::<T>() {
            self.clear();
        }
        let layout = Layout::array::<T>(self.cap).expect("it was valid in new");
        if layout.size() != 0 {
            // SAFETY: allocated in `new` with this same layout, and every
            // value has been dropped.
            unsafe { alloc::dealloc(self.ptr.as_ptr().cast(), layout) };
        }
    }
}

impl<T: std::fmt::Debug> std::fmt::Debug for RingBuf<T> {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.debug_list().entries(self.iter()).finish()
    }
}
