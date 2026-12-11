# gdb -q -x sessions/5-spawner.gdb ../starter/build/debug/spawner
# By default gdb stays with the parent and the child crashes unobserved.
set follow-fork-mode child
run
bt
frame function worker
print name
