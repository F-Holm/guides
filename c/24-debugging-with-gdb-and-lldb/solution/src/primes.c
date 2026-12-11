/* Fixed bug 3: the trial division stopped at d * d < n, so it never tried
 * d = sqrt(n) and squares of primes (4, 9, 25, 49) were counted as primes. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

static bool is_prime(int n) {
    if (n < 2) {
        return false;
    }
    for (int d = 2; d * d <= n; d++) {
        if (n % d == 0) {
            return false;
        }
    }
    return true;
}

int main(int argc, char *argv[]) {
    int limit = argc > 1 ? atoi(argv[1]) : 100;
    int count = 0;
    for (int n = 2; n < limit; n++) {
        if (is_prime(n)) {
            count++;
        }
    }
    printf("%d primes below %d\n", count, limit);
    return 0;
}
