#ifndef SYS_H
#define SYS_H

#include <stddef.h>
#include <sys/types.h>

/* Thin wrappers around system calls. With SAFECP_FAIL=<call>:<n>[:<errno>]
 * in the environment, the n-th call of <call> fails with that errno (EIO by
 * default). This makes every error path testable. */
int sys_open(const char *path, int flags, mode_t mode);
ssize_t sys_read(int fd, void *buf, size_t len);
ssize_t sys_write(int fd, const void *buf, size_t len);
int sys_fsync(int fd);
int sys_close(int fd);
int sys_rename(const char *from, const char *to);
void *sys_malloc(size_t size);

#endif /* SYS_H */
