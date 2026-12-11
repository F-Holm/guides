#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "parse.h"
#include "run.h"

/* Returns 1 if the command was a built-in (and sets *exit_shell for "exit"). */
static int run_builtin(const struct pipeline *p, int *status, int *exit_shell) {
    if (p->ncmds != 1 || p->in_file != NULL || p->out_file != NULL) {
        return 0;
    }
    char **argv = p->cmds[0].argv;

    if (strcmp(argv[0], "cd") == 0) {
        const char *dir = argv[1] != NULL ? argv[1] : getenv("HOME");
        if (dir == NULL || chdir(dir) != 0) {
            fprintf(stderr, "msh: cd: %s: %s\n", dir ? dir : "", strerror(dir ? errno : ENOENT));
            *status = 1;
        } else {
            *status = 0;
        }
        return 1;
    }
    if (strcmp(argv[0], "exit") == 0) {
        if (argv[1] != NULL) {
            *status = atoi(argv[1]) & 0xFF;
        }
        *exit_shell = 1;
        return 1;
    }
    return 0;
}

int main(void) {
    /* Ctrl-C and Ctrl-\ should reach the running command, not the shell. */
    struct sigaction ign = {.sa_handler = SIG_IGN};
    sigemptyset(&ign.sa_mask);
    sigaction(SIGINT, &ign, NULL);
    sigaction(SIGQUIT, &ign, NULL);

    int interactive = isatty(STDIN_FILENO);
    char *line = NULL;
    size_t cap = 0;
    int status = 0;
    int exit_shell = 0;

    while (!exit_shell) {
        if (interactive) {
            fputs("msh$ ", stdout);
            fflush(stdout);
        }
        if (getline(&line, &cap, stdin) < 0) {
            if (interactive) {
                putchar('\n');
            }
            break;
        }

        struct pipeline p;
        if (pipeline_parse(line, &p) != 0) {
            status = 2;
        } else if (p.ncmds > 0 && !run_builtin(&p, &status, &exit_shell)) {
            status = pipeline_run(&p);
        }
        pipeline_free(&p);
    }

    free(line);
    return status;
}
