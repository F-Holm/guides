#include "value.h"

#include <stdlib.h>
#include <string.h>

struct value {
    enum value_kind kind;
    union { /* anonymous union: v->number instead of v->as.number */
        bool boolean;
        double number;
        char *string;
        struct {
            struct value **items;
            size_t len;
            size_t cap;
        } list;
    };
};

static struct value *alloc_value(enum value_kind kind) {
    struct value *v = calloc(1, sizeof *v);
    if (v != NULL) {
        v->kind = kind;
    }
    return v;
}

struct value *value_null(void) {
    return alloc_value(VALUE_NULL);
}

struct value *value_bool(bool b) {
    struct value *v = alloc_value(VALUE_BOOL);
    if (v != NULL) {
        v->boolean = b;
    }
    return v;
}

struct value *value_number(double d) {
    struct value *v = alloc_value(VALUE_NUMBER);
    if (v != NULL) {
        v->number = d;
    }
    return v;
}

struct value *value_string(const char *s) {
    struct value *v = alloc_value(VALUE_STRING);
    if (v == NULL) {
        return NULL;
    }
    size_t len = strlen(s);
    v->string = malloc(len + 1);
    if (v->string == NULL) {
        free(v);
        return NULL;
    }
    memcpy(v->string, s, len + 1);
    return v;
}

struct value *value_list(void) {
    return alloc_value(VALUE_LIST); /* calloc: items = NULL, len = cap = 0 */
}

int value_list_push(struct value *list, struct value *item) {
    if (list == NULL || list->kind != VALUE_LIST) {
        return -1;
    }
    if (list->list.len == list->list.cap) {
        size_t cap = list->list.cap ? list->list.cap * 2 : 4;
        struct value **items = realloc(list->list.items, cap * sizeof *items);
        if (items == NULL) {
            return -1;
        }
        list->list.items = items;
        list->list.cap = cap;
    }
    list->list.items[list->list.len++] = item;
    return 0;
}

enum value_kind value_kind(const struct value *v) {
    return v->kind;
}

size_t value_len(const struct value *v) {
    return v->kind == VALUE_LIST ? v->list.len : 0;
}

const struct value *value_at(const struct value *v, size_t i) {
    return (v->kind == VALUE_LIST && i < v->list.len) ? v->list.items[i] : NULL;
}

static void print_string(const char *s, FILE *out) {
    fputc('"', out);
    for (; *s != '\0'; s++) {
        if (*s == '"' || *s == '\\') {
            fputc('\\', out);
        }
        fputc(*s, out);
    }
    fputc('"', out);
}

void value_print(const struct value *v, FILE *out) {
    switch (v->kind) { /* no default: -Wswitch flags any kind we forget */
    case VALUE_NULL:
        fputs("null", out);
        break;
    case VALUE_BOOL:
        fputs(v->boolean ? "true" : "false", out);
        break;
    case VALUE_NUMBER:
        fprintf(out, "%g", v->number);
        break;
    case VALUE_STRING:
        print_string(v->string, out);
        break;
    case VALUE_LIST:
        fputc('[', out);
        for (size_t i = 0; i < v->list.len; i++) {
            if (i > 0) {
                fputs(", ", out);
            }
            value_print(v->list.items[i], out);
        }
        fputc(']', out);
        break;
    }
}

bool value_equal(const struct value *a, const struct value *b) {
    if (a->kind != b->kind) {
        return false;
    }
    switch (a->kind) {
    case VALUE_NULL:
        return true;
    case VALUE_BOOL:
        return a->boolean == b->boolean;
    case VALUE_NUMBER:
        return a->number == b->number;
    case VALUE_STRING:
        return strcmp(a->string, b->string) == 0;
    case VALUE_LIST:
        if (a->list.len != b->list.len) {
            return false;
        }
        for (size_t i = 0; i < a->list.len; i++) {
            if (!value_equal(a->list.items[i], b->list.items[i])) {
                return false;
            }
        }
        return true;
    }
    return false;
}

struct value *value_clone(const struct value *v) {
    switch (v->kind) {
    case VALUE_NULL:
        return value_null();
    case VALUE_BOOL:
        return value_bool(v->boolean);
    case VALUE_NUMBER:
        return value_number(v->number);
    case VALUE_STRING:
        return value_string(v->string);
    case VALUE_LIST: {
        struct value *copy = value_list();
        if (copy == NULL) {
            return NULL;
        }
        for (size_t i = 0; i < v->list.len; i++) {
            struct value *item = value_clone(v->list.items[i]);
            if (item == NULL || value_list_push(copy, item) != 0) {
                value_free(item);
                value_free(copy);
                return NULL;
            }
        }
        return copy;
    }
    }
    return NULL;
}

void value_free(struct value *v) {
    if (v == NULL) {
        return;
    }
    switch (v->kind) {
    case VALUE_NULL:
    case VALUE_BOOL:
    case VALUE_NUMBER:
        break;
    case VALUE_STRING:
        free(v->string);
        break;
    case VALUE_LIST:
        for (size_t i = 0; i < v->list.len; i++) {
            value_free(v->list.items[i]);
        }
        free(v->list.items);
        break;
    }
    free(v);
}
