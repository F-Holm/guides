# gdb -q -x sessions/1-orders.gdb --args ../starter/build/debug/orders
# "terminate called after throwing an instance of 'std::invalid_argument'":
# stop where the exception is thrown, before the stack is gone.
catch throw
run
bt
frame function '(anonymous namespace)::parse_quantity'
print text
up
print item
print quantity
