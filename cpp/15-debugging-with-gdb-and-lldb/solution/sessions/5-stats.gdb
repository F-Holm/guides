# gdb -q -x sessions/5-stats.gdb ../starter/build/debug/stats
# The double mean is right; the int and long means are not. One template,
# three instantiations: list them, and stop in mean<int> only.
info functions mean
break '(anonymous namespace)::mean<int>'
run
advance 14
print sum
print values.size()
print sum / 4
print sum / 4.0
finish
