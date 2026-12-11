#include "run.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

/* Runs in the child, after fork: set up fds and signals, then exec. Never returns. */
static void exec_child(const struct pipeline *p, size_t i, int in_fd, int out_fd, int unused_fd) {
    /* The shell ignores these; the command must get the default behavior back. */
    signal(SIGINT, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);

    if (i == 0 && p->in_file != NULL) {
        in_fd = open(p->in_file, O_RDONLY);
        if (in_fd < 0) {
            fprintf(stderr, "msh: %s: %s\n", p->in_file, strerror(errno));
            _exit(1);
        }
    }
    if (i == p->ncmds - 1 && p->out_file != NULL) {
        out_fd = open(p->out_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (out_fd < 0) {
            fprintf(stderr, "msh: %s: %s\n", p->out_file, strerror(errno));
            _exit(1);
        }
    }

    if (in_fd != STDIN_FILENO) {
        dup2(in_fd, STDIN_FILENO);
        close(in_fd);
    }
    if (out_fd != STDOUT_FILENO) {
        dup2(out_fd, STDOUT_FILENO);
        close(out_fd);
    }
    if (unused_fd >= 0) {
        close(unused_fd); /* the read end of our own output pipe belongs to the next stage */
    }

    char *const *argv = p->cmds[i].argv;
    execvp(argv[0], argv);
    if (errno == ENOENT) {
        fprintf(stderr, "msh: %s: command not found\n", argv[0]);
        _exit(127);
    }
    fprintf(stderr, "msh: %s: %s\n", argv[0], strerror(errno));
    _exit(126);
}

int pipeline_run(const struct pipeline *p) {
    pid_t *pids = calloc(p->ncmds, sizeof *pids);
    if (pids == NULL) {
        perror("msh");
        return 1;
    }

    int prev_read = STDIN_FILENO; /* where stage i reads from */
    size_t started = 0;

    for (size_t i = 0; i < p->ncmds; i++) {
        int fds[2] = {-1, STDOUT_FILENO};
        if (i + 1 < p->ncmds && pipe(fds) != 0) {
            perror("msh: pipe");
            break;
        }

        fflush(NULL); /* do not duplicate unflushed stdio buffers into the child */
        pid_t pid = fork();
        if (pid < 0) {
            perror("msh: fork");
            if (fds[0] >= 0) {
                close(fds[0]);
                close(fds[1]);
            }
            break;
        }
        if (pid == 0) {
            exec_child(p, i, prev_read, fds[1], fds[0]);
        }
        pids[started++] = pid;

        /* Parent: close what the children own now, or readers never see EOF. */
        if (prev_read != STDIN_FILENO) {
            close(prev_read);
        }
        if (fds[1] != STDOUT_FILENO) {
            close(fds[1]);
        }
        prev_read = fds[0];
    }
    if (prev_read != STDIN_FILENO && prev_read >= 0) {
        close(prev_read); /* only after an early break */
    }

    int status = 1;
    for (size_t i = 0; i < started; i++) {
        int st;
        while (waitpid(pids[i], &st, 0) < 0) {
            if (errno != EINTR) {
                perror("msh: waitpid");
                break;
            }
        }
        if (i == p->ncmds - 1) { /* the pipeline's status is its last command's */
            status = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st);
            if (WIFSIGNALED(st)) {
                printf("[signal %d]\n", WTERMSIG(st));
            } else if (status != 0) {
                printf("[exit %d]\n", status);
            }
        }
    }
    free(pids);
    return status;
}
