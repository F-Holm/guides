# ulimit -c unlimited; ../starter/build/debug/orders; gdb -q -x sessions/6-core.gdb ../starter/build/debug/orders core
# Post-mortem: the throw site is still on the stack, because no handler unwound it.
bt
frame function '(anonymous namespace)::parse_quantity'
print text
