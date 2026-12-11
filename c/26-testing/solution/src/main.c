/* semver: a small CLI over the library.
 *   semver sort            read versions from stdin, print them in precedence order
 *   semver cmp A B         print <, = or >
 *   semver bump PART V     PART is major, minor or patch */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "semver.h"

#define MAX_VERSIONS 10000

struct entry {
    struct semver v;
    char text[3 * 21 + 2 * SEMVER_MAX_TEXT + 8];
};

static int cmp_entries(const void *a, const void *b) {
    return semver_compare(&((const struct entry *)a)->v, &((const struct entry *)b)->v);
}

static int parse_or_complain(const char *text, struct semver *v) {
    enum semver_error e = semver_parse(text, v);
    if (e != SEMVER_OK) {
        fprintf(stderr, "semver: %s: %s\n", text, semver_strerror(e));
        return -1;
    }
    return 0;
}

static int cmd_sort(void) {
    static struct entry entries[MAX_VERSIONS];
    size_t n = 0;
    char line[512];
    int status = EXIT_SUCCESS;
    for (unsigned long lineno = 1; fgets(line, sizeof line, stdin) != NULL; lineno++) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') {
            continue;
        }
        if (n == MAX_VERSIONS) {
            fprintf(stderr, "semver: more than %d versions\n", MAX_VERSIONS);
            return EXIT_FAILURE;
        }
        if (semver_parse(line, &entries[n].v) != SEMVER_OK) {
            fprintf(stderr, "semver: line %lu: invalid version: %s\n", lineno, line);
            status = EXIT_FAILURE; /* report every bad line, then fail */
            continue;
        }
        semver_format(&entries[n].v, entries[n].text, sizeof entries[n].text);
        n++;
    }
    qsort(entries, n, sizeof entries[0], cmp_entries);
    for (size_t i = 0; i < n; i++) {
        puts(entries[i].text);
    }
    return status;
}

int main(int argc, char *argv[]) {
    if (argc == 2 && strcmp(argv[1], "sort") == 0) {
        return cmd_sort();
    }
    if (argc == 4 && strcmp(argv[1], "cmp") == 0) {
        struct semver a, b;
        if (parse_or_complain(argv[2], &a) != 0 || parse_or_complain(argv[3], &b) != 0) {
            return EXIT_FAILURE;
        }
        int c = semver_compare(&a, &b);
        puts(c < 0 ? "<" : c > 0 ? ">" : "=");
        return EXIT_SUCCESS;
    }
    if (argc == 4 && strcmp(argv[1], "bump") == 0) {
        static const char *names[] = {"major", "minor", "patch"};
        struct semver v;
        int part = -1;
        for (int i = 0; i < 3; i++) {
            if (strcmp(argv[2], names[i]) == 0) {
                part = i;
            }
        }
        if (part < 0 || parse_or_complain(argv[3], &v) != 0) {
            return EXIT_FAILURE;
        }
        if (semver_bump(&v, (enum semver_part)part) != 0) {
            fprintf(stderr, "semver: %s overflows\n", names[part]);
            return EXIT_FAILURE;
        }
        char out[sizeof ((struct entry *)0)->text];
        semver_format(&v, out, sizeof out);
        puts(out);
        return EXIT_SUCCESS;
    }
    fprintf(stderr, "usage: semver sort | semver cmp A B | semver bump major|minor|patch VERSION\n");
    return EXIT_FAILURE;
}
