# gdb -q -x sessions/1-inventory.gdb --args ../starter/build/debug/inventory banana kiwi
run
# The crash is inside libc (strcmp); frame 0 has no source. Go up to our code.
bt
frame 1
print it
print name
info locals
