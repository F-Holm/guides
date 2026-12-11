// A build script: Cargo compiles and runs it before compiling the crate.
// Here it passes facts about the build to the code, as environment variables
// read with env!() at compile time.
use std::process::Command;

fn main() {
    let rustc = std::env::var("RUSTC").unwrap_or_else(|_| "rustc".into());
    let version = Command::new(&rustc)
        .arg("--version")
        .output()
        .ok()
        .and_then(|o| String::from_utf8(o.stdout).ok())
        .unwrap_or_default();
    println!("cargo::rustc-env=CONVERT_RUSTC={}", version.trim());
    // Cargo sets these for build scripts only; forward them to the crate.
    for var in ["TARGET", "PROFILE", "OPT_LEVEL"] {
        println!(
            "cargo::rustc-env=CONVERT_{var}={}",
            std::env::var(var).unwrap_or_default()
        );
    }
    // Run again only when this file changes, not on every source change.
    println!("cargo::rerun-if-changed=build.rs");
}
