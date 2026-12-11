/* Always check asserts in --selftest, even in builds that define NDEBUG. */
#undef NDEBUG

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "strutil.h"

static void selftest(void) {
    char a[] = "  hello world \t\n";
    assert(strcmp(str_trim(a), "hello world") == 0);
    char b[] = "";
    assert(strcmp(str_trim(b), "") == 0);
    char c[] = "   ";
    assert(strcmp(str_trim(c), "") == 0);
    char d[] = "x";
    assert(strcmp(str_trim(d), "x") == 0);

    assert(str_is_identifier("port"));
    assert(str_is_identifier("_max_2"));
    assert(!str_is_identifier(""));
    assert(!str_is_identifier("9lives"));
    assert(!str_is_identifier("a-b"));

    char buf[6];
    assert(str_copy(buf, sizeof buf, "hello") == 5 && strcmp(buf, "hello") == 0); /* exact fit */
    assert(str_copy(buf, sizeof buf, "hello!") == 6 && strcmp(buf, "hello") == 0); /* truncated */
    assert(str_copy(buf, sizeof buf, "") == 0 && buf[0] == '\0');
    assert(str_copy(buf, 0, "abc") == 3); /* size 0: writes nothing */

    char key[16], value[16];
    assert(parse_line("a = 1", key, sizeof key, value, sizeof value) == PARSE_OK);
    assert(strcmp(key, "a") == 0 && strcmp(value, "1") == 0);
    assert(parse_line("  # c", key, sizeof key, value, sizeof value) == PARSE_EMPTY);
    assert(parse_line("a = \"x\\\"y\"", key, sizeof key, value, sizeof value) == PARSE_OK);
    assert(strcmp(value, "x\"y") == 0);
    assert(parse_line("a = 0123456789abcdef", key, sizeof key, value, sizeof value) ==
           PARSE_TOO_LONG);

    puts("selftest: OK");
}

/* Reads one line; returns 0 at EOF, 1 for a complete line, -1 for an overlong
 * line (whose remainder is consumed so it is not mistaken for a new line). */
static int read_line(FILE *in, char *buf, size_t size) {
    if (fgets(buf, (int)size, in) == NULL) {
        return 0;
    }
    if (strchr(buf, '\n') != NULL || feof(in)) {
        return 1;
    }
    int ch;
    while ((ch = getc(in)) != EOF && ch != '\n') {
        /* discard */
    }
    return -1;
}

int main(int argc, char *argv[]) {
    if (argc > 1 && strcmp(argv[1], "--selftest") == 0) {
        selftest();
        return EXIT_SUCCESS;
    }

    const char *name = argc > 1 ? argv[1] : "<stdin>";
    FILE *in = argc > 1 ? fopen(argv[1], "r") : stdin;
    if (in == NULL) {
        perror(name);
        return EXIT_FAILURE;
    }

    char line[CONFIG_MAX_LINE];
    char key[128];
    char value[CONFIG_MAX_LINE];
    int status = EXIT_SUCCESS;
    int r;

    for (unsigned lineno = 1; (r = read_line(in, line, sizeof line)) != 0; lineno++) {
        enum parse_status st =
            r < 0 ? PARSE_TOO_LONG : parse_line(line, key, sizeof key, value, sizeof value);

        if (st == PARSE_OK) {
            printf("%s=%s\n", key, value);
        } else if (st != PARSE_EMPTY) {
            fprintf(stderr, "%s:%u: %s\n", name, lineno, parse_status_str(st));
            status = EXIT_FAILURE;
        }
    }

    if (in != stdin) {
        fclose(in);
    }
    return status;
}
