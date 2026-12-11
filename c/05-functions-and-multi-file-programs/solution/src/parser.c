#include "parser.h"

#include <limits.h>
#include <stddef.h>

#include "lexer.h"

/* The first error wins; once set, the rule functions unwind without doing work. */
static const char *error_message;

/* Mutual recursion: expr -> term -> factor -> expr, so declare before use. */
static long expr(void);
static long term(void);
static long factor(void);

static void fail(const char *message) {
    if (error_message == NULL) {
        error_message = message;
    }
}

static bool is_op(struct token t, char op) {
    return t.kind == TOK_OP && t.op == op;
}

static long apply(char op, long a, long b) {
    long r = 0;
    switch (op) {
    case '+':
        if (__builtin_add_overflow(a, b, &r)) {
            fail("overflow");
        }
        break;
    case '-':
        if (__builtin_sub_overflow(a, b, &r)) {
            fail("overflow");
        }
        break;
    case '*':
        if (__builtin_mul_overflow(a, b, &r)) {
            fail("overflow");
        }
        break;
    case '/':
    case '%':
        if (b == 0) {
            fail("division by zero");
        } else if (a == LONG_MIN && b == -1) {
            fail("overflow");
        } else {
            r = (op == '/') ? a / b : a % b;
        }
        break;
    }
    return r;
}

/* expr := term (('+' | '-') term)* */
static long expr(void) {
    long value = term();
    while (error_message == NULL) {
        struct token t = lexer_peek();
        if (!is_op(t, '+') && !is_op(t, '-')) {
            break;
        }
        lexer_next();
        value = apply(t.op, value, term());
    }
    return value;
}

/* term := factor (('*' | '/' | '%') factor)* */
static long term(void) {
    long value = factor();
    while (error_message == NULL) {
        struct token t = lexer_peek();
        if (!is_op(t, '*') && !is_op(t, '/') && !is_op(t, '%')) {
            break;
        }
        lexer_next();
        value = apply(t.op, value, factor());
    }
    return value;
}

/* factor := NUMBER | '(' expr ')' | '-' factor */
static long factor(void) {
    struct token t = lexer_next();

    switch (t.kind) {
    case TOK_NUMBER:
        return t.value;
    case TOK_OVERFLOW:
        fail("number too large");
        return 0;
    case TOK_END:
        fail("unexpected end of input");
        return 0;
    case TOK_INVALID:
        fail("invalid character");
        return 0;
    case TOK_OP:
        break;
    }

    if (t.op == '(') {
        long value = expr();
        if (error_message == NULL && !is_op(lexer_next(), ')')) {
            fail("expected ')'");
        }
        return value;
    }
    if (t.op == '-') {
        return apply('-', 0, factor());
    }
    fail("unexpected operator");
    return 0;
}

bool parse_expression(const char *src, long *result, const char **error) {
    error_message = NULL;
    lexer_init(src);

    long value = expr();
    if (error_message == NULL) {
        struct token t = lexer_next();
        if (t.kind == TOK_INVALID) {
            fail("invalid character");
        } else if (t.kind != TOK_END) {
            fail("unexpected trailing input");
        }
    }

    if (error_message != NULL) {
        *error = error_message;
        return false;
    }
    *result = value;
    return true;
}
