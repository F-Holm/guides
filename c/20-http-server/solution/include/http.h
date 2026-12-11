#ifndef HTTP_H
#define HTTP_H

/* Serves HTTP/1.x requests on a connected socket until the connection should
 * be closed (the caller closes fd). root must be an absolute, real path. */
void http_serve_connection(int fd, const char *root, const char *peer);

#endif /* HTTP_H */
