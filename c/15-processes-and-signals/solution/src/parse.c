#include "parse.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int is_special(const char *tok) {
    return strcmp(tok, "|") == 0 || strcmp(tok, "<") == 0 || strcmp(tok, ">") == 0;
}

/* Appends tok to cmd->argv (keeping room for the final NULL). */
static int push_arg(struct command *cmd, char *tok) {
    char **argv = realloc(cmd->argv, (cmd->argc + 2) * sizeof *argv);
    if (argv == NULL) {
        return -1;
    }
    argv[cmd->argc++] = tok;
    argv[cmd->argc] = NULL;
    cmd->argv = argv;
    return 0;
}

static struct command *push_command(struct pipeline *p) {
    struct command *cmds = realloc(p->cmds, (p->ncmds + 1) * sizeof *cmds);
    if (cmds == NULL) {
        return NULL;
    }
    p->cmds = cmds;
    p->cmds[p->ncmds] = (struct command){0};
    return &p->cmds[p->ncmds++];
}

static int syntax_error(const char *near) {
    fprintf(stderr, "msh: syntax error near '%s'\n", near);
    return -1;
}

int pipeline_parse(const char *line, struct pipeline *p) {
    *p = (struct pipeline){0};

    /* Copy the line, putting spaces around | < > so they become separate tokens. */
    size_t len = strlen(line);
    p->storage = malloc(3 * len + 1);
    if (p->storage == NULL) {
        perror("msh");
        return -1;
    }
    char *w = p->storage;
    for (const char *r = line; *r != '\0'; r++) {
        if (*r == '|' || *r == '<' || *r == '>') {
            *w++ = ' ';
            *w++ = *r;
            *w++ = ' ';
        } else {
            *w++ = *r;
        }
    }
    *w = '\0';

    struct command *cur = NULL;
    size_t out_cmd = 0; /* index of the command that has "> file" */
    char *save;
    for (char *tok = strtok_r(p->storage, " \t\r\n", &save); tok != NULL;
         tok = strtok_r(NULL, " \t\r\n", &save)) {
        if (strcmp(tok, "|") == 0) {
            if (cur == NULL || cur->argc == 0) {
                return syntax_error("|");
            }
            cur = NULL; /* the next word starts a new command */
            continue;
        }
        if (cur == NULL && (cur = push_command(p)) == NULL) {
            perror("msh");
            return -1;
        }
        if (strcmp(tok, "<") == 0 || strcmp(tok, ">") == 0) {
            char *file = strtok_r(NULL, " \t\r\n", &save);
            if (file == NULL || is_special(file)) {
                return syntax_error(file != NULL ? file : "newline");
            }
            if (tok[0] == '<') {
                if (p->ncmds != 1) {
                    return syntax_error("<"); /* only the first command reads a file */
                }
                p->in_file = file;
            } else {
                p->out_file = file;
                out_cmd = p->ncmds - 1;
            }
            continue;
        }
        if (push_arg(cur, tok) != 0) {
            perror("msh");
            return -1;
        }
    }

    if (p->ncmds > 0 && (cur == NULL || cur->argc == 0)) {
        return syntax_error(cur == NULL ? "|" : "newline"); /* "ls |" or "> f" alone */
    }
    if (p->out_file != NULL && out_cmd != p->ncmds - 1) {
        return syntax_error(">"); /* only the last command writes a file */
    }
    return 0;
}

void pipeline_free(struct pipeline *p) {
    for (size_t i = 0; i < p->ncmds; i++) {
        free(p->cmds[i].argv);
    }
    free(p->cmds);
    free(p->storage);
    *p = (struct pipeline){0};
}
