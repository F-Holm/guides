# gdb -q -x sessions/7-optimized.gdb --args ../starter/build/release/primes
break is_prime
run
info locals
print n
bt
