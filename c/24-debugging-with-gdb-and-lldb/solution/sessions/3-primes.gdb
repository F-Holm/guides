# gdb -q -x sessions/3-primes.gdb --args ../starter/build/debug/primes
# 9 is reported as prime. Stop inside the loop, only when n == 9.
break primes.c:12 if n == 9
run
print d
print n % d
next
next
# We are at "return true" after a single iteration (d = 2). Why did d = 3 not run?
print 3 * 3 < n
finish
