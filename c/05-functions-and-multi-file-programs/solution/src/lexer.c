#include "lexer.h"

#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"

/* Module state: internal linkage, invisible to other files. */
static const char *pos;
static struct token lookahead;
static bool has_lookahead;

void lexer_init(const char *src) {
    pos = src;
    has_lookahead = false;
}

static struct token scan(void) {
    while (isspace((unsigned char)*pos)) {
        pos++;
    }

    struct token t = {.kind = TOK_END};
    if (*pos == '\0') {
        return t;
    }

    if (isdigit((unsigned char)*pos)) {
        char *end;
        errno = 0;
        t.value = strtol(pos, &end, 10);
        t.kind = (errno == ERANGE) ? TOK_OVERFLOW : TOK_NUMBER;
        pos = end;
        return t;
    }

    t.op = *pos++;
    t.kind = strchr("+-*/%()", t.op) != NULL ? TOK_OP : TOK_INVALID;
    return t;
}

static void trace(struct token t) {
    switch (t.kind) {
    case TOK_END:
        fprintf(stderr, "token END\n");
        break;
    case TOK_NUMBER:
        fprintf(stderr, "token NUMBER %ld\n", t.value);
        break;
    case TOK_OP:
        fprintf(stderr, "token '%c'\n", t.op);
        break;
    case TOK_INVALID:
        fprintf(stderr, "token INVALID '%c'\n", t.op);
        break;
    case TOK_OVERFLOW:
        fprintf(stderr, "token OVERFLOW\n");
        break;
    }
}

struct token lexer_peek(void) {
    if (!has_lookahead) {
        lookahead = scan();
        has_lookahead = true;
    }
    return lookahead;
}

struct token lexer_next(void) {
    struct token t = lexer_peek();
    has_lookahead = false;
    if (calc_verbose) {
        trace(t);
    }
    return t;
}
