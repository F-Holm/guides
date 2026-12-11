/* Bug 5 (crash in a child process): the parent forks a worker and waits.
 *   WORKER_NAME=w1 ./spawner    worker w1 (2 chars) handled 3 jobs
 *   ./spawner                   worker died with signal 11
 * Debugging the parent alone shows nothing wrong: the crash is in the child. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int worker(void) {
    const char *name = getenv("WORKER_NAME");
    printf("worker %s (%zu chars) handled 3 jobs\n", name, strlen(name));
    return 0;
}

int main(void) {
    fflush(stdout);
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        exit(worker());
    }
    int status;
    waitpid(pid, &status, 0);
    if (WIFSIGNALED(status)) {
        fprintf(stderr, "worker died with signal %d\n", WTERMSIG(status));
        return 1;
    }
    return WEXITSTATUS(status);
}
