# rust-gdb -x sessions/1-orders.gdb --args ../starter/target/debug/orders ../starter/data/orders.txt
break core::panicking::panic_fmt
run
bt
frame function orders::load
info locals
