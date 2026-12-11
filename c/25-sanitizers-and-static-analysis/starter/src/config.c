/* Bug class: bugs on error paths that tests never run.
 * Tools: static analysis (gcc -fanalyzer, clang --analyze, clang-tidy, cppcheck)
 * Prints the first line (at most 254 characters) of a file, upper-cased if it
 * starts with '!':   ./config /etc/hostname
 * Two bugs hide on paths that ordinary runs never take. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *first_line(const char *path) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        return NULL;
    }
    char *buf = malloc(256);
    if (buf == NULL) {
        return NULL;
    }
    if (fgets(buf, 256, f) == NULL) {      /* empty file */
        free(buf);
        fclose(f);
        return NULL;
    }
    if (strchr(buf, '\n') == NULL && !feof(f)) {
        fclose(f);
        return NULL;                       /* line too long */
    }
    fclose(f);
    buf[strcspn(buf, "\n")] = '\0';
    return buf;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: config FILE\n");
        return EXIT_FAILURE;
    }
    char *line = first_line(argv[1]);
    if (line == NULL) {
        fprintf(stderr, "config: cannot read %s\n", argv[1]);
        return EXIT_FAILURE;
    }
    if (line[0] == '!') {
        for (char *p = line; *p != '\0'; p++) {
            *p = (char)toupper((unsigned char)*p);
        }
    }
    puts(line);
    free(line);
    return 0;
}
