//! cargo run --example drops: when values move, and when they are dropped.
struct Noisy(&'static str);

impl Drop for Noisy {
    fn drop(&mut self) {
        println!("  drop {}", self.0);
    }
}

fn consume(n: Noisy) {
    println!("  consume({}) runs", n.0);
} // n is dropped here: the function owned it

fn inspect(n: &Noisy) {
    println!("  inspect(&{}) runs", n.0);
} // a borrow: nothing is dropped

fn main() {
    println!("1. locals drop in reverse order of declaration");
    {
        let _a = Noisy("a");
        let _b = Noisy("b");
    }
    println!("2. moving into a function transfers ownership");
    let c = Noisy("c");
    consume(c);
    println!("   (back in main)");
    println!("3. borrowing does not");
    let d = Noisy("d");
    inspect(&d);
    println!("   (back in main, d still alive)");
    println!("4. assigning over a value drops the old one");
    let mut e = Noisy("e1");
    println!("   (e is {})", e.0);
    e = Noisy("e2");
    println!("   (e is now {})", e.0);
    println!("5. a Vec drops its elements in order");
    let v = vec![Noisy("v0"), Noisy("v1")];
    drop(v);
    println!("6. end of main: d and e drop, in reverse order");
}
