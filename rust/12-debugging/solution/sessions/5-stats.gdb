# rust-gdb -x sessions/5-stats.gdb --args ../starter/target/debug/deps/bugs-<hash> tests::averages_each_window --exact
# (cargo test --no-run prints the test binary's path)
break lib.rs:13 if i == 2
run
info locals
next
next
print out
