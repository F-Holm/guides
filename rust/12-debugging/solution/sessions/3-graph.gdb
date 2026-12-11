# rust-gdb -x sessions/3-graph.gdb --args ../starter/target/debug/graph ../starter/data/plan.txt
break core::panicking::panic_fmt
run
# The tasks point to each other: printing one in full never ends.
set print max-depth 3
bt -frame-arguments presence
frame function graph::finish_time
print *task
frame 13
print *task
frame 21
print *task
