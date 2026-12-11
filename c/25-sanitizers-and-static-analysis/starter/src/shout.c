/* Bug class: heap buffer overflow.            Tool: AddressSanitizer, valgrind
 * Prints its arguments in upper case:  ./shout hello world  ->  HELLO WORLD */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *upper_copy(const char *s) {
    char *copy = malloc(strlen(s));
    if (copy == NULL) {
        return NULL;
    }
    strcpy(copy, s);
    for (char *p = copy; *p != '\0'; p++) {
        *p = (char)toupper((unsigned char)*p);
    }
    return copy;
}

int main(int argc, char *argv[]) {
    for (int i = 1; i < argc; i++) {
        char *u = upper_copy(argv[i]);
        if (u == NULL) {
            return EXIT_FAILURE;
        }
        printf("%s%s", u, i + 1 < argc ? " " : "\n");
        free(u);
    }
    return 0;
}
