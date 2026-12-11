#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "parser.h"

static int next_expression_id(void) {
    static int id = 0; /* keeps its value between calls */
    return ++id;
}

static int is_blank(const char *s) {
    return s[strspn(s, " \t\r\n")] == '\0';
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "-v") == 0) {
        calc_verbose = true;
    }

    char line[1024];
    while (fgets(line, sizeof line, stdin) != NULL) {
        if (is_blank(line)) {
            continue;
        }

        long result;
        const char *error;
        int id = next_expression_id();

        if (parse_expression(line, &result, &error)) {
            printf("[%d] %ld\n", id, result);
        } else {
            printf("[%d] error: %s\n", id, error);
        }
    }
    return EXIT_SUCCESS;
}
