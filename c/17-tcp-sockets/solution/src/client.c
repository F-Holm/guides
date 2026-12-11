#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "net.h"

#define MAX_FRAME 65536

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: client <host> <port>\n");
        return EXIT_FAILURE;
    }

    int fd = tcp_connect(argv[1], argv[2]);
    if (fd < 0) {
        return EXIT_FAILURE;
    }

    static char resp[MAX_FRAME + 1];
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int status = EXIT_SUCCESS;

    while ((n = getline(&line, &cap, stdin)) > 0) {
        line[strcspn(line, "\r\n")] = '\0';
        size_t len = strlen(line);
        if (len > MAX_FRAME) {
            fprintf(stderr, "client: request too long\n");
            continue;
        }
        if (send_frame(fd, line, (uint32_t)len) != NET_OK) {
            fprintf(stderr, "client: send: %s\n", strerror(errno));
            status = EXIT_FAILURE;
            break;
        }

        uint32_t rlen;
        int rc = recv_frame(fd, resp, MAX_FRAME, &rlen);
        if (rc == NET_EOF) {
            fprintf(stderr, "client: server closed the connection\n");
            status = EXIT_FAILURE;
            break;
        }
        if (rc != NET_OK) {
            fprintf(stderr, "client: receive: %s\n",
                    rc == NET_TOO_LARGE ? "response too large" : strerror(errno));
            status = EXIT_FAILURE;
            break;
        }
        resp[rlen] = '\0';
        puts(resp);
        if (strcmp(line, "QUIT") == 0) {
            break;
        }
    }

    free(line);
    close(fd);
    return status;
}
