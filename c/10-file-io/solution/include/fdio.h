#ifndef FDIO_H
#define FDIO_H

#include <stddef.h>
#include <sys/types.h>

/* write() until all len bytes are written; retries on EINTR. 0 or -1. */
int write_all(int fd, const void *buf, size_t len);

/* read() that retries on EINTR. Returns bytes read, 0 at EOF, -1 on error. */
ssize_t read_retry(int fd, void *buf, size_t len);

#endif /* FDIO_H */
