# ulimit -c unlimited; ../starter/build/debug/inventory banana kiwi   (writes a core file)
# gdb -q -x sessions/6-core.gdb ../starter/build/debug/inventory core
bt
frame 1
print it
