#include <errno.h>
#include <limits.h>
#include <netdb.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "http.h"
#include "net.h"
#include "queue.h"

#define QUEUE_CAPACITY 64
#define IDLE_TIMEOUT_S 5

static char root[PATH_MAX];

/* The queue stores pointers and NULL means "closed", so encode fd + 1. */
static void *fd_to_item(int fd) {
    return (void *)(intptr_t)(fd + 1);
}

static int item_to_fd(void *item) {
    return (int)(intptr_t)item - 1;
}

static void *worker(void *arg) {
    struct queue *q = arg;
    void *item;
    while ((item = queue_pop(q)) != NULL) {
        int fd = item_to_fd(item);

        struct sockaddr_storage addr;
        socklen_t alen = sizeof addr;
        char peer[64] = "?";
        if (getpeername(fd, (struct sockaddr *)&addr, &alen) == 0) {
            getnameinfo((struct sockaddr *)&addr, alen, peer, sizeof peer, NULL, 0, NI_NUMERICHOST);
        }

        struct timeval tv = {.tv_sec = IDLE_TIMEOUT_S};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); /* idle keep-alive limit */

        http_serve_connection(fd, root, peer);
        close(fd);
    }
    return NULL;
}

static void usage(void) {
    fprintf(stderr, "usage: httpd [-p PORT] [-t THREADS] <docroot>\n");
    exit(EXIT_FAILURE);
}

int main(int argc, char *argv[]) {
    const char *port = "8080";
    int nthreads = 4;
    int i = 1;
    for (; i + 1 < argc && argv[i][0] == '-'; i += 2) {
        if (strcmp(argv[i], "-p") == 0) {
            port = argv[i + 1];
        } else if (strcmp(argv[i], "-t") == 0) {
            nthreads = atoi(argv[i + 1]);
        } else {
            usage();
        }
    }
    if (i != argc - 1 || nthreads < 1 || nthreads > 1024) {
        usage();
    }
    if (realpath(argv[i], root) == NULL) {
        perror(argv[i]);
        return EXIT_FAILURE;
    }

    signal(SIGPIPE, SIG_IGN);
    int lfd = tcp_listen(port);
    if (lfd < 0) {
        return EXIT_FAILURE;
    }

    struct queue q;
    if (queue_init(&q, QUEUE_CAPACITY) != 0) {
        fprintf(stderr, "httpd: out of memory\n");
        return EXIT_FAILURE;
    }
    for (int t = 0; t < nthreads; t++) {
        pthread_t tid;
        int rc = pthread_create(&tid, NULL, worker, &q);
        if (rc != 0) {
            fprintf(stderr, "httpd: pthread_create: %s\n", strerror(rc));
            return EXIT_FAILURE;
        }
        pthread_detach(tid); /* the server runs until killed */
    }
    fprintf(stderr, "httpd: serving %s on port %s with %d threads\n", root, port, nthreads);

    for (;;) {
        int fd = accept(lfd, NULL, NULL);
        if (fd < 0) {
            if (errno != EINTR) {
                perror("accept");
            }
            continue;
        }
        queue_push(&q, fd_to_item(fd)); /* blocks when all workers are busy: backpressure */
    }
}
