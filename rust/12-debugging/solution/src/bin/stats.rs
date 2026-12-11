//! stats FILE: the 3-day moving average of one number per line.
fn main() {
    let path = std::env::args().nth(1).expect("usage: stats FILE");
    let values: Vec<f64> = std::fs::read_to_string(path)
        .unwrap()
        .lines()
        .map(|l| l.trim().parse().unwrap())
        .collect();
    for (day, avg) in bugs::moving_average(&values, 3).iter().enumerate() {
        println!("days {}-{}: {avg:.2}", day + 1, day + 3);
    }
}
