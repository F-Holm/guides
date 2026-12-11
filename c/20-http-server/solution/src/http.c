#include "http.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_HEADER 8192
#define MAX_TARGET 2048
#define MAX_REQUESTS 100
#define SERVER_NAME "httpd-c/1.0"

#ifdef MSG_NOSIGNAL
#define SEND_FLAGS MSG_NOSIGNAL
#else
#define SEND_FLAGS 0
#endif

/* What we learned from one request; filled in step by step. */
struct request {
    char method[8];
    char target[MAX_TARGET + 1];
    char version[16];
    bool http11;
    bool keep_alive;
    bool is_head;
    int status;
    long long bytes; /* body bytes sent, for the log */
};

static int send_all(int fd, const void *buf, size_t len) {
    const char *p = buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, SEND_FLAGS);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        p += n;
        len -= (size_t)n;
    }
    return 0;
}

static const char *reason_phrase(int status) {
    switch (status) {
    case 200: return "OK";
    case 301: return "Moved Permanently";
    case 400: return "Bad Request";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 413: return "Content Too Large";
    case 414: return "URI Too Long";
    case 431: return "Request Header Fields Too Large";
    case 500: return "Internal Server Error";
    case 505: return "HTTP Version Not Supported";
    default: return "Unknown";
    }
}

static const char *mime_type(const char *path) {
    static const struct {
        const char *ext;
        const char *type;
    } types[] = {
        {"html", "text/html; charset=utf-8"}, {"htm", "text/html; charset=utf-8"},
        {"css", "text/css; charset=utf-8"},   {"js", "text/javascript; charset=utf-8"},
        {"json", "application/json"},         {"txt", "text/plain; charset=utf-8"},
        {"png", "image/png"},                 {"jpg", "image/jpeg"},
        {"jpeg", "image/jpeg"},               {"gif", "image/gif"},
        {"svg", "image/svg+xml"},             {"ico", "image/x-icon"},
        {"pdf", "application/pdf"},           {"wasm", "application/wasm"},
    };
    const char *dot = strrchr(path, '.');
    const char *slash = strrchr(path, '/');
    if (dot != NULL && (slash == NULL || dot > slash)) {
        for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
            if (strcasecmp(dot + 1, types[i].ext) == 0) {
                return types[i].type;
            }
        }
    }
    return "application/octet-stream";
}

/* Sends the status line and the common headers. */
static int send_head(int fd, struct request *r, const char *content_type, long long length,
                     const char *extra) {
    char date[64];
    time_t now = time(NULL);
    struct tm tm;
    gmtime_r(&now, &tm);
    strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S GMT", &tm);

    char head[1024 + MAX_TARGET];
    int n = snprintf(head, sizeof head,
                     "HTTP/1.1 %d %s\r\n"
                     "Server: " SERVER_NAME "\r\n"
                     "Date: %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %lld\r\n"
                     "Connection: %s\r\n"
                     "%s"
                     "\r\n",
                     r->status, reason_phrase(r->status), date, content_type, length,
                     r->keep_alive ? "keep-alive" : "close", extra ? extra : "");
    if (n < 0 || (size_t)n >= sizeof head) {
        return -1;
    }
    return send_all(fd, head, (size_t)n);
}

/* Error responses: a tiny HTML body. Errors other than 404/405 close the connection. */
static int send_error(int fd, struct request *r, int status, const char *extra) {
    r->status = status;
    if (status != 404 && status != 405 && status != 403 && status != 301) {
        r->keep_alive = false;
    }
    char body[256];
    int len = snprintf(body, sizeof body, "<!doctype html><title>%d %s</title><h1>%d %s</h1>\n",
                       status, reason_phrase(status), status, reason_phrase(status));
    if (send_head(fd, r, "text/html; charset=utf-8", len, extra) != 0) {
        return -1;
    }
    if (!r->is_head) {
        r->bytes = len;
        return send_all(fd, body, (size_t)len);
    }
    return 0;
}

static int hex_value(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Percent-decodes src (up to '?' or '#') into dst. -1 on invalid input or %00. */
static int url_decode(const char *src, char *dst, size_t dst_size) {
    size_t n = 0;
    for (; *src != '\0' && *src != '?' && *src != '#'; src++) {
        int c = (unsigned char)*src;
        if (c == '%') {
            int hi = hex_value(src[1]);
            int lo = hi < 0 ? -1 : hex_value(src[2]);
            if (lo < 0) {
                return -1;
            }
            c = hi * 16 + lo;
            if (c == 0) {
                return -1;
            }
            src += 2;
        }
        if (n + 1 >= dst_size) {
            return -1;
        }
        dst[n++] = (char)c;
    }
    dst[n] = '\0';
    return 0;
}

static bool has_dotdot_segment(const char *path) {
    for (const char *p = path; (p = strstr(p, "..")) != NULL; p += 2) {
        bool starts = p == path || p[-1] == '/';
        bool ends = p[2] == '\0' || p[2] == '/';
        if (starts && ends) {
            return true;
        }
    }
    return false;
}

static bool inside_root(const char *real, const char *root) {
    size_t n = strlen(root);
    return strncmp(real, root, n) == 0 && (real[n] == '/' || real[n] == '\0');
}

/* Resolves the target and sends the file (or an error / redirect). */
static int serve_target(int fd, struct request *r, const char *root) {
    char decoded[MAX_TARGET + 1];
    if (r->target[0] != '/' || url_decode(r->target, decoded, sizeof decoded) != 0) {
        return send_error(fd, r, 400, NULL);
    }
    if (has_dotdot_segment(decoded)) {
        return send_error(fd, r, 403, NULL);
    }

    char path[PATH_MAX];
    if ((size_t)snprintf(path, sizeof path, "%s%s", root, decoded) >= sizeof path) {
        return send_error(fd, r, 414, NULL);
    }

    struct stat st;
    if (stat(path, &st) != 0) {
        return send_error(fd, r, errno == EACCES ? 403 : 404, NULL);
    }
    if (S_ISDIR(st.st_mode)) {
        size_t len = strlen(decoded);
        if (decoded[len - 1] != '/') {
            char location[MAX_TARGET + 32];
            size_t raw = strcspn(r->target, "?#"); /* redirect to the original spelling + '/' */
            snprintf(location, sizeof location, "Location: %.*s/\r\n", (int)raw, r->target);
            return send_error(fd, r, 301, location);
        }
        if ((size_t)snprintf(path, sizeof path, "%s%sindex.html", root, decoded) >= sizeof path ||
            stat(path, &st) != 0) {
            return send_error(fd, r, 404, NULL);
        }
    }
    if (!S_ISREG(st.st_mode)) {
        return send_error(fd, r, 403, NULL);
    }

    /* Second line of defense: symlinks must not lead outside the root. */
    char real[PATH_MAX];
    if (realpath(path, real) == NULL || !inside_root(real, root)) {
        return send_error(fd, r, 403, NULL);
    }

    int file = open(real, O_RDONLY);
    if (file < 0) {
        return send_error(fd, r, errno == EACCES ? 403 : 404, NULL);
    }
    r->status = 200;
    int rc = send_head(fd, r, mime_type(real), (long long)st.st_size, NULL);
    if (rc == 0 && !r->is_head) {
        char buf[65536];
        ssize_t n;
        while ((n = read(file, buf, sizeof buf)) > 0) {
            if (send_all(fd, buf, (size_t)n) != 0) {
                rc = -1;
                break;
            }
            r->bytes += n;
        }
        if (n < 0) {
            rc = -1; /* headers already sent: all we can do is close */
        }
    }
    close(file);
    return rc;
}

static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') {
        s++;
    }
    char *e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\t')) {
        e--;
    }
    *e = '\0';
    return s;
}

/* Parses the header block (NUL-terminated, without the final blank line) and
 * responds. Returns 0 to keep going, -1 to close the connection. */
static int handle_request(int fd, char *head, const char *root, const char *peer) {
    struct request r = {.status = 0, .keep_alive = false};
    int rc;

    char *save;
    char *line = strtok_r(head, "\r\n", &save);
    char *sp1 = line ? strchr(line, ' ') : NULL;
    char *sp2 = sp1 ? strchr(sp1 + 1, ' ') : NULL;
    if (sp1 == NULL || sp2 == NULL || strchr(sp2 + 1, ' ') != NULL || sp1 == line || sp2 == sp1 + 1) {
        rc = send_error(fd, &r, 400, NULL);
        goto log;
    }
    *sp1 = '\0';
    *sp2 = '\0';
    snprintf(r.method, sizeof r.method, "%s", line);
    snprintf(r.version, sizeof r.version, "%s", sp2 + 1);
    if (strlen(sp1 + 1) > MAX_TARGET) {
        rc = send_error(fd, &r, 414, NULL);
        goto log;
    }
    snprintf(r.target, sizeof r.target, "%s", sp1 + 1);

    if (strcmp(r.version, "HTTP/1.1") == 0) {
        r.http11 = true;
    } else if (strcmp(r.version, "HTTP/1.0") != 0) {
        rc = send_error(fd, &r, strncmp(r.version, "HTTP/", 5) == 0 ? 505 : 400, NULL);
        goto log;
    }

    bool has_host = false, has_body = false, conn_close = false, conn_keep = false;
    while ((line = strtok_r(NULL, "\r\n", &save)) != NULL) {
        char *colon = strchr(line, ':');
        if (colon == NULL || colon == line) {
            rc = send_error(fd, &r, 400, NULL);
            goto log;
        }
        *colon = '\0';
        char *name = line;
        char *value = trim(colon + 1);
        if (strcasecmp(name, "Host") == 0) {
            has_host = true;
        } else if (strcasecmp(name, "Connection") == 0) {
            conn_close = strcasecmp(value, "close") == 0;
            conn_keep = strcasecmp(value, "keep-alive") == 0;
        } else if (strcasecmp(name, "Content-Length") == 0) {
            has_body = strtoll(value, NULL, 10) != 0;
        } else if (strcasecmp(name, "Transfer-Encoding") == 0) {
            has_body = true;
        }
    }
    r.keep_alive = r.http11 ? !conn_close : conn_keep;
    r.is_head = strcmp(r.method, "HEAD") == 0;

    if (r.http11 && !has_host) {
        rc = send_error(fd, &r, 400, NULL);
    } else if (has_body) {
        rc = send_error(fd, &r, 413, NULL); /* never parse a body as the next request */
    } else if (strcmp(r.method, "GET") != 0 && !r.is_head) {
        rc = send_error(fd, &r, 405, "Allow: GET, HEAD\r\n");
    } else {
        rc = serve_target(fd, &r, root);
    }

log:
    fprintf(stderr, "%s \"%s %s %s\" %d %lld\n", peer, r.method[0] ? r.method : "-",
            r.target[0] ? r.target : "-", r.version[0] ? r.version : "-", r.status, r.bytes);
    return (rc == 0 && r.keep_alive) ? 0 : -1;
}

void http_serve_connection(int fd, const char *root, const char *peer) {
    char buf[MAX_HEADER + 1];
    size_t len = 0;

    for (int served = 0; served < MAX_REQUESTS;) {
        /* Is a complete header block already buffered (pipelining)? */
        buf[len] = '\0';
        char *end = strstr(buf, "\r\n\r\n");
        if (end == NULL) {
            if (len == MAX_HEADER) {
                struct request r = {0};
                send_error(fd, &r, 431, NULL);
                fprintf(stderr, "%s \"-\" 431 %lld\n", peer, r.bytes);
                return;
            }
            ssize_t n = recv(fd, buf + len, MAX_HEADER - len, 0);
            if (n < 0 && errno == EINTR) {
                continue;
            }
            if (n <= 0) {
                return; /* EOF, error, or idle timeout (SO_RCVTIMEO) */
            }
            len += (size_t)n;
            continue;
        }

        *end = '\0';
        size_t consumed = (size_t)(end - buf) + 4;
        char head[MAX_HEADER + 1];
        memcpy(head, buf, consumed - 3); /* includes the '\0' we wrote */
        memmove(buf, buf + consumed, len - consumed);
        len -= consumed;

        served++;
        if (handle_request(fd, head, root, peer) != 0) {
            return;
        }
    }
}
