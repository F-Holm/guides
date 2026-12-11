# rust-gdb -x sessions/4-relay.gdb ../starter/target/debug/relay
# It hangs: press Ctrl-C (run.sh sends SIGINT from outside), then:
run
info threads
thread apply all bt
thread 2
frame function relay::main::{closure#0}
info locals
