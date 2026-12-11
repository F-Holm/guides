//! cargo run --example overflow -- 200 100
//! Adds two u8 values. What happens past 255 depends on the profile.
fn main() {
    let args: Vec<u8> = std::env::args()
        .skip(1)
        .map(|a| a.parse().expect("a number from 0 to 255"))
        .collect();
    let [a, b] = args[..] else {
        eprintln!("usage: overflow A B");
        std::process::exit(2);
    };
    println!("{a} + {b} = {}", a + b);
    println!("wrapping_add:   {}", a.wrapping_add(b));
    println!("checked_add:    {:?}", a.checked_add(b));
    println!("saturating_add: {}", a.saturating_add(b));
}
