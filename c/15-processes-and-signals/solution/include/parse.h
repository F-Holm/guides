#ifndef PARSE_H
#define PARSE_H

#include <stddef.h>

struct command {
    char **argv; /* NULL-terminated, ready for execvp */
    size_t argc;
};

struct pipeline {
    struct command *cmds;
    size_t ncmds;
    const char *in_file;  /* "< file" on the first command, or NULL */
    const char *out_file; /* "> file" on the last command, or NULL */
    char *storage;        /* tokens point into this buffer */
};

/* Parses one line. Returns 0 on success (ncmds may be 0 for a blank line),
 * or -1 after printing a syntax error. Free with pipeline_free in both cases. */
int pipeline_parse(const char *line, struct pipeline *p);

void pipeline_free(struct pipeline *p);

#endif /* PARSE_H */
