#include "csv.h"

#include <stdlib.h>

enum state { FIELD_START, PLAIN, QUOTED, QUOTE_IN_QUOTED };

struct csv_parser {
    char separator;
    csv_field_fn on_field;
    csv_row_fn on_row;
    void *user;
    enum state state;
    csv_status status;
    size_t row;
    size_t fields; /* in the current row */
    char *buf;     /* the current field */
    size_t len, cap;
};

csv_parser *csv_new(char separator, csv_field_fn on_field, csv_row_fn on_row, void *user)
{
    csv_parser *p = calloc(1, sizeof *p);
    if (!p)
        return NULL;
    p->separator = separator;
    p->on_field = on_field;
    p->on_row = on_row;
    p->user = user;
    return p;
}

void csv_free(csv_parser *p)
{
    if (p) {
        free(p->buf);
        free(p);
    }
}

static csv_status push(csv_parser *p, char c)
{
    if (p->len == p->cap) {
        size_t cap = p->cap ? p->cap * 2 : 64;
        char *buf = realloc(p->buf, cap);
        if (!buf)
            return CSV_ERR_MEMORY;
        p->buf = buf;
        p->cap = cap;
    }
    p->buf[p->len++] = c;
    return CSV_OK;
}

static csv_status end_field(csv_parser *p)
{
    int stop = p->on_field(p->user, p->len ? p->buf : "", p->len);
    p->len = 0;
    p->fields++;
    p->state = FIELD_START;
    return stop ? CSV_ERR_STOPPED : CSV_OK;
}

static csv_status end_row(csv_parser *p)
{
    csv_status s = end_field(p);
    if (s != CSV_OK)
        return s;
    p->fields = 0;
    return p->on_row(p->user, p->row++) ? CSV_ERR_STOPPED : CSV_OK;
}

static csv_status step(csv_parser *p, char c)
{
    if (p->state == QUOTED) {
        if (c != '"')
            return push(p, c);
        p->state = QUOTE_IN_QUOTED;
        return CSV_OK;
    }
    if (c == '"') {
        if (p->state == PLAIN)
            return CSV_ERR_QUOTE;
        if (p->state == QUOTE_IN_QUOTED) { /* "" is one quote */
            p->state = QUOTED;
            return push(p, c);
        }
        p->state = QUOTED;
        return CSV_OK;
    }
    if (c == p->separator)
        return end_field(p);
    if (c == '\n') {
        /* An empty line is not a row. */
        if (p->state == FIELD_START && p->fields == 0)
            return CSV_OK;
        return end_row(p);
    }
    if (c == '\r')
        return CSV_OK;
    if (p->state == QUOTE_IN_QUOTED)
        return CSV_ERR_QUOTE;
    p->state = PLAIN;
    return push(p, c);
}

csv_status csv_feed(csv_parser *p, const char *data, size_t len)
{
    for (size_t i = 0; i < len && p->status == CSV_OK; i++)
        p->status = step(p, data[i]);
    return p->status;
}

csv_status csv_finish(csv_parser *p)
{
    if (p->status != CSV_OK)
        return p->status;
    if (p->state == QUOTED)
        p->status = CSV_ERR_QUOTE;
    else if (p->state != FIELD_START || p->fields > 0)
        p->status = end_row(p);
    return p->status;
}

const char *csv_strerror(csv_status status)
{
    switch (status) {
    case CSV_OK: return "ok";
    case CSV_ERR_MEMORY: return "out of memory";
    case CSV_ERR_QUOTE: return "misplaced or unclosed quote";
    case CSV_ERR_STOPPED: return "stopped by the caller";
    }
    return "unknown error";
}
