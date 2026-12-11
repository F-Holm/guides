# ../starter/build/debug/bank &     (prints its PID and hangs)
# gdb -q -x sessions/4-bank.gdb -p <PID>
info threads
thread apply all bt
thread 2
frame function do_transfer
print *t
print t->from->lock.__data.__owner
print t->to->lock.__data.__owner
thread 3
frame function do_transfer
print *t
print t->from->lock.__data.__owner
print t->to->lock.__data.__owner
detach
