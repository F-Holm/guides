//! buildinfo: what Cargo and the build script recorded about this build.
fn main() {
    println!(
        "package:   {} {}",
        env!("CARGO_PKG_NAME"),
        env!("CARGO_PKG_VERSION")
    );
    println!("compiler:  {}", env!("CONVERT_RUSTC"));
    println!("target:    {}", env!("CONVERT_TARGET"));
    println!(
        "profile:   {} (opt-level {})",
        env!("CONVERT_PROFILE"),
        env!("CONVERT_OPT_LEVEL")
    );
    println!("debug_assertions: {}", cfg!(debug_assertions));
    println!("overflow-checks:  {}", overflow_checks());
}

// What does u8 255 + 1 do in this build? With overflow checks it panics;
// without them it wraps to 0. black_box hides the value from the optimizer,
// which would otherwise reject the overflow at compile time.
fn overflow_checks() -> bool {
    let x: u8 = std::hint::black_box(255);
    let previous = std::panic::take_hook();
    std::panic::set_hook(Box::new(|_| {})); // no panic message on stderr
    // With panic = "abort" a panic here would end the process. That is fine:
    // the release profile has no overflow checks, so it never panics.
    let panicked = std::panic::catch_unwind(|| std::hint::black_box(x + 1)).is_err();
    std::panic::set_hook(previous);
    panicked
}
