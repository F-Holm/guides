/* Fixed: every early return now releases what was acquired before it
 * (the FILE when malloc fails, the buffer when the line is too long). */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE 256

static char *first_line(const char *path) {
    FILE *f = fopen(path, "r");
    if (f == NULL) {
        return NULL;
    }
    char *buf = malloc(MAX_LINE);
    if (buf == NULL) {
        fclose(f);
        return NULL;
    }
    char *nl = NULL;
    int ok = fgets(buf, MAX_LINE, f) != NULL &&            /* not empty */
             ((nl = strchr(buf, '\n')) != NULL || feof(f)); /* not too long */
    fclose(f);
    if (!ok) {
        free(buf);
        return NULL;
    }
    if (nl != NULL) {
        *nl = '\0';
    }
    return buf;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: config FILE\n");
        return EXIT_FAILURE;
    }
    char *line = first_line(argv[1]);
    if (line == NULL) {
        fprintf(stderr, "config: cannot read %s (missing, empty, or first line too long)\n", argv[1]);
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
