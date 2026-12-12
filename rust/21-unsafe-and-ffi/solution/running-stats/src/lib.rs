//! Running statistics (Welford's algorithm), as a Rust library...

pub mod ffi;

/// Mean and variance of a stream of numbers, in constant memory.
#[derive(Debug, Clone, Default)]
pub struct Stats {
    count: u64,
    mean: f64,
    /// The sum of squared distances to the mean.
    m2: f64,
    min: f64,
    max: f64,
}

impl Stats {
    /// # Panics
    ///
    /// If the value is not finite.
    pub fn push(&mut self, x: f64) {
        assert!(x.is_finite(), "not a finite number: {x}");
        (self.min, self.max) = if self.count == 0 {
            (x, x)
        } else {
            (self.min.min(x), self.max.max(x))
        };
        self.count += 1;
        let delta = x - self.mean;
        self.mean += delta / self.count as f64;
        self.m2 += delta * (x - self.mean);
    }

    pub fn count(&self) -> u64 {
        self.count
    }

    pub fn mean(&self) -> Option<f64> {
        (self.count > 0).then_some(self.mean)
    }

    /// The sample variance, which needs two values.
    pub fn variance(&self) -> Option<f64> {
        (self.count > 1).then(|| self.m2 / (self.count - 1) as f64)
    }

    pub fn range(&self) -> Option<(f64, f64)> {
        (self.count > 0).then_some((self.min, self.max))
    }
}
