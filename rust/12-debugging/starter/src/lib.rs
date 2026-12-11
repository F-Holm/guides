//! Statistics helpers used by the `stats` binary.

/// The average of each run of `window` consecutive values: for 5 values and
/// a window of 3, three averages.
pub fn moving_average(values: &[f64], window: usize) -> Vec<f64> {
    let mut out = Vec::new();
    let mut sum = 0.0;
    for (i, &x) in values.iter().enumerate() {
        sum += x;
        if i >= window {
            sum -= values[i - window];
        }
        if i > window {
            out.push(sum / window as f64);
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn averages_each_window() {
        assert_eq!(
            moving_average(&[1.0, 2.0, 3.0, 4.0, 5.0], 3),
            [2.0, 3.0, 4.0]
        );
    }

    #[test]
    fn window_of_one_is_the_input() {
        assert_eq!(moving_average(&[4.0, 8.0], 1), [4.0, 8.0]);
    }
}
