/* Fixed: the copy needs strlen(s) + 1 bytes, for the terminating '\0'. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *upper_copy(const char *s) {
    size_t len = strlen(s);
    char *copy = malloc(len + 1);
    if (copy == NULL) {
        return NULL;
    }
    memcpy(copy, s, len + 1); /* the length is known: no need for strcpy */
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
