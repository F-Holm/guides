# cargo build --profile crash; ulimit -c unlimited
# ../starter/target/crash/orders ../starter/data/orders.txt     (leaves ./core)
# rust-gdb -x sessions/6-core.gdb ../starter/target/crash/orders core
bt
frame function orders::load
print line
print totals
