//! Compiles the C library and links it into this crate.
fn main() {
    cc::Build::new()
        .file("csrc/csv.c")
        .std("c17")
        .flag_if_supported("-Wextra")
        .flag_if_supported("-Wpedantic")
        .compile("csv_demo"); // libcsv_demo.a
    println!("cargo::rerun-if-changed=csrc");
}
