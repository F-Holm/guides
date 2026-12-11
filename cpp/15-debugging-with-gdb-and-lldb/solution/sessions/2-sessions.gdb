# gdb -q -x sessions/2-sessions.gdb ../starter/build/debug/sessions
# bo (90) and ed (40) expired, but survive. Stop at each erase.
break sessions.cpp:16
run
print sessions
print it
next
# erase() moved the next element (bo) into the erased slot: `it` points to it now...
print it
next
# ...and the loop's ++it skipped it without checking.
print it
continue
print sessions
print it
