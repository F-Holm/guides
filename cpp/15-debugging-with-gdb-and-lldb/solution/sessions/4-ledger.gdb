# ../starter/build/debug/ledger & gdb -q -x sessions/4-ledger.gdb -p $!
# The program hangs. Attach, and see what it waits for.
info threads
bt
frame function '(anonymous namespace)::Ledger::deposit'
print who
print amount
# __owner is the LWP that holds the mutex: compare it with `info threads`.
print this->mutex_
detach
