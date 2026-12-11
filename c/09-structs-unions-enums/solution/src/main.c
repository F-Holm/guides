#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "value.h"

/* --- layout ---------------------------------------------------------------- */

struct padded { /* members in a careless order */
    char c;
    double d;
    short s;
    char e;
};

struct packed { /* same members, largest alignment first */
    double d;
    short s;
    char c;
    char e;
};

#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFF
static_assert(sizeof(struct packed) == 16, "struct packed should have 2 bytes of tail padding");
#endif

#define SHOW(type, member) \
    printf("  %-3s offset %zu\n", #member, offsetof(struct type, member))

static int run_layout(void) {
    printf("struct padded:  size %zu\n", sizeof(struct padded));
    SHOW(padded, c);
    SHOW(padded, d);
    SHOW(padded, s);
    SHOW(padded, e);
    printf("struct packed:  size %zu\n", sizeof(struct packed));
    SHOW(packed, d);
    SHOW(packed, s);
    SHOW(packed, c);
    SHOW(packed, e);
    return EXIT_SUCCESS;
}

/* --- demo ------------------------------------------------------------------ */

/* Pushes item into list; on failure frees item and returns -1. */
static int push(struct value *list, struct value *item) {
    if (item == NULL || value_list_push(list, item) != 0) {
        value_free(item);
        return -1;
    }
    return 0;
}

static struct value *build_demo(void) {
    struct value *root = value_list();
    struct value *inner = value_list();
    if (root == NULL || inner == NULL) {
        value_free(root);
        value_free(inner);
        return NULL;
    }

    if (push(inner, value_bool(true)) != 0 || push(inner, value_null()) != 0) {
        value_free(inner);
        value_free(root);
        return NULL;
    }

    /* Until inner is pushed, we still own it and must free it on failure. */
    if (push(root, value_number(1)) != 0 || push(root, value_string("two")) != 0) {
        value_free(inner);
        value_free(root);
        return NULL;
    }
    /* From here on, inner belongs to root (or push() already freed it). */
    if (push(root, inner) != 0 ||
        push(root, value_string("quote \" and backslash \\")) != 0 ||
        push(root, value_number(3.5)) != 0) {
        value_free(root);
        return NULL;
    }
    return root;
}

static int run_demo(void) {
    struct value *v = build_demo();
    if (v == NULL) {
        fprintf(stderr, "values: out of memory\n");
        return EXIT_FAILURE;
    }
    value_print(v, stdout);
    putchar('\n');

    struct value *copy = value_clone(v);
    if (copy == NULL) {
        fprintf(stderr, "values: out of memory\n");
        value_free(v);
        return EXIT_FAILURE;
    }
    printf("clone equal: %s\n", value_equal(v, copy) ? "yes" : "no");

    value_free(copy);
    value_free(v);
    return EXIT_SUCCESS;
}

int main(int argc, char *argv[]) {
    if (argc == 2 && strcmp(argv[1], "demo") == 0) {
        return run_demo();
    }
    if (argc == 2 && strcmp(argv[1], "layout") == 0) {
        return run_layout();
    }
    fprintf(stderr, "usage: values demo | layout\n");
    return EXIT_FAILURE;
}
