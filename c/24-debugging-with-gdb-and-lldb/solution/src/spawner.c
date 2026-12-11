/* Fixed bug 5: getenv() returns NULL when the variable is not set, and the
 * child passed it to strlen(). The worker now falls back to a default name. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int worker(void) {
    const char *name = getenv("WORKER_NAME");
    if (name == NULL || name[0] == '\0') {
        name = "anonymous";
    }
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
