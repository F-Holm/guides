# rust-gdb -x sessions/2-stock.gdb ../starter/target/debug/stock
# Overflow checks are on in debug builds: each failure has its own function.
break core::panicking::panic_const::panic_const_sub_overflow
run
bt
up
print *item
print quantity
