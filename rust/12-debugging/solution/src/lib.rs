//! Statistics helpers used by the `stats` binary.

/// The average of each run of `window` consecutive values: for 5 values and
/// a window of 3, three averages. Panics if `window` is 0.
pub fn moving_average(values: &[f64], window: usize) -> Vec<f64> {
    assert!(window > 0, "the window must hold at least one value");
    let mut out = Vec::new();
    let mut sum = 0.0;
    for (i, &x) in values.iter().enumerate() {
        sum += x;
        if i >= window {
            sum -= values[i - window];
        }
        // values[i + 1 - window ..= i] is a full window from i = window - 1 on.
        if i + 1 >= window {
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

    #[test]
    fn short_input_gives_nothing() {
        assert!(moving_average(&[1.0, 2.0], 3).is_empty());
        assert_eq!(moving_average(&[1.0, 2.0, 3.0], 3), [2.0]);
    }
}
