/* Bug class: use of an uninitialized value.   Tool: MemorySanitizer (clang), valgrind
 *   ./options -v -n 3    ->  verbose, 3 repetitions
 *   ./options            ->  depends on whatever was on the stack */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct options {
    int verbose;
    int count;
};

void parse_options(int argc, char *argv[], struct options *o);

int main(int argc, char *argv[]) {
    struct options o;
    parse_options(argc, argv, &o);
    if (o.verbose) {
        printf("verbose, ");
    }
    printf("%d repetitions\n", o.count);
    return 0;
}

/* Defined after main and not static, so the compiler cannot easily see that
 * some fields are left unset (compilers only warn about what they can prove). */
void parse_options(int argc, char *argv[], struct options *o) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0) {
            o->verbose = 1;
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            o->count = atoi(argv[++i]);
        }
    }
}
