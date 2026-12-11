/* Bug class: undefined behavior (signed integer overflow).      Tool: UBSan
 * Prints the sum and mean of its arguments, and a hash of their text:
 *   ./stats 1 2 3                       sum 6, mean 2.00, hash 0x...
 *   ./stats 2000000000 2000000000       the sum overflows: anything may happen */
#include <stdio.h>
#include <stdlib.h>

static int hash(const char *s) {
    int h = 0;
    while (*s != '\0') {
        h = h * 31 + (unsigned char)*s++;   /* overflows after ~6 characters */
    }
    return h;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "usage: stats N...\n");
        return EXIT_FAILURE;
    }
    int sum = 0;
    int h = 0;
    for (int i = 1; i < argc; i++) {
        sum += atoi(argv[i]);
        h ^= hash(argv[i]);
    }
    printf("sum %d, mean %.2f, hash %#x\n", sum, (double)sum / (argc - 1), (unsigned)h);
    return 0;
}
