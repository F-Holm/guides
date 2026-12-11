# 20 · HTTP server

## Goals

- Understand the HTTP/1.1 message format well enough to implement it.
- Parse requests defensively: limits, malformed input, path traversal.
- Serve static files with the correct status codes and headers, including keep-alive.
- Test servers with `curl`, and load-test them.

## HTTP/1.1 messages

HTTP is a text protocol over TCP. Lines end with **CRLF** (`\r\n`), and an empty line separates the headers from the body.

```
GET /docs/index.html HTTP/1.1\r\n          ← request line: method, target, version
Host: localhost:8080\r\n                   ← headers: "Name: value", names are case-insensitive
User-Agent: curl/8.5.0\r\n
Accept: */*\r\n
\r\n                                        ← end of the headers (no body for GET)
```

```
HTTP/1.1 200 OK\r\n                        ← status line: version, code, reason phrase
Content-Type: text/html; charset=utf-8\r\n
Content-Length: 1234\r\n                   ← exact body length in bytes
Date: Thu, 10 Dec 2026 21:04:05 GMT\r\n
Connection: keep-alive\r\n
\r\n
<!doctype html>...                          ← body: exactly Content-Length bytes
```

`HEAD` is `GET` without the body: the same headers, `Content-Length` included, but no bytes after the blank line.

## Status codes you will use

| Code | When |
|------|------|
| 200 OK | success |
| 301 Moved Permanently | `/dir` → `/dir/` (with a `Location` header) |
| 400 Bad Request | malformed request line or headers, a missing `Host` in HTTP/1.1 |
| 403 Forbidden | the path escapes the document root, or no permission |
| 404 Not Found | the file does not exist |
| 405 Method Not Allowed | for example `POST` on a static server; must include an `Allow: GET, HEAD` header |
| 413 Content Too Large | a request body the server will not accept |
| 414 URI Too Long | |
| 431 Request Header Fields Too Large | |
| 500 Internal Server Error | an unexpected failure (I/O error) |
| 505 HTTP Version Not Supported | not `HTTP/1.0` or `HTTP/1.1` |

## Connection management

- **HTTP/1.1 defaults to keep-alive**: several requests reuse one TCP connection. The server closes it when the client sends `Connection: close`, after an error, after an idle timeout, or after N requests.
- **HTTP/1.0 defaults to close**, unless the client sends `Connection: keep-alive`.
- **Pipelining**: a client may send several requests without waiting for the responses. Bytes after the first request's blank line belong to the next request, so keep them in the buffer.
- `Content-Length` is what makes keep-alive possible: the client knows where each body ends.

## Parsing defensively

The request is **untrusted input** from the network:

1. Read until `\r\n\r\n`, but at most N bytes (8 KiB is common). Too large → 431.
2. Split the request line into exactly three parts (method, target, version), else → 400.
3. The target must start with `/`. **Percent-decode** it (`%20` → space). Reject `%00` and invalid escapes. Drop the query string (`?...`).
4. **Path traversal**: `GET /../../etc/passwd` must not escape the document root. Reject any `..` path segment *after* decoding (`%2e%2e` is `..`). As a second line of defense, resolve the final path with `realpath` and check that it still starts with the root (symlinks!).
5. Headers: split on the first `:`, trim the spaces, and compare names case-insensitively (`strcasecmp`, POSIX).
6. A body you do not expect (`Content-Length` > 0, or `Transfer-Encoding`) → 413 or 400, then close the connection. Otherwise the leftover body bytes would be parsed as the next request (*request smuggling*).

## Serving a file

```c
int fd = open(path, O_RDONLY);
struct stat st;
fstat(fd, &st);                          /* size for Content-Length; S_ISDIR -> index.html */
send headers...
while ((n = read(fd, buf, sizeof buf)) > 0) send_all(client, buf, n);
```

On Linux, `sendfile(client, fd, &offset, count)` copies file data to the socket inside the kernel, with no user-space buffer.

The `Content-Type` comes from the file extension: `.html` → `text/html; charset=utf-8`, `.css` → `text/css`, `.js` → `text/javascript`, `.png` → `image/png`, `.json` → `application/json`, and `application/octet-stream` otherwise.

`Date` uses the IMF-fixdate format, always in GMT: `strftime(buf, n, "%a, %d %b %Y %H:%M:%S GMT", gmtime_r(&now, &tm))`. (The `%a` and `%b` names depend on the locale; C programs start in the "C" locale, which gives the English names.)

## Concurrency model

This exercise uses the **worker pool** from exercise 16: the main thread `accept`s connections and pushes the client descriptors into the bounded queue, and N worker threads each serve one connection at a time. Keep-alive connections tie up a worker, so set an idle timeout with `SO_RCVTIMEO`. Exercise 19's event loop is the other classic design: nginx uses it.

## Testing

```sh
curl -v http://localhost:8080/                         # see the request and response headers
curl -I http://localhost:8080/                         # HEAD
curl --path-as-is http://localhost:8080/../etc/passwd  # curl normally normalizes ".." away
curl -v http://localhost:8080/a http://localhost:8080/b   # "Re-using existing connection"
printf 'GET / HTTP/1.1\r\nHost: x\r\n\r\nGET /a HTTP/1.1\r\nHost: x\r\n\r\n' | nc localhost 8080   # pipelining
ab -k -n 10000 -c 50 http://127.0.0.1:8080/            # load test (apache2-utils); or wrk, hey, oha
```

## Debugging tips

- Run under gdb/lldb with a single worker thread (`-t 1`) to keep the threads simple.
- `curl --trace-ascii -` shows exactly what curl sends and receives, CRLFs included.
- Log every request in a "common log" line: `client "GET /path HTTP/1.1" status bytes`.
- Hangs with `curl`: usually a wrong or missing `Content-Length` (curl waits for more body bytes), or a missing blank line after the headers.

## Common pitfalls

- `\n` instead of `\r\n` in responses (most clients tolerate it; the spec does not).
- A `Content-Length` that does not match the body (HEAD responses: send the header, not the body).
- Path traversal through encoded dots or symlinks.
- Assuming the whole request arrives in one `recv`.
- Not limiting header size, so one client can exhaust memory.
- `realpath` belongs to the X/Open (XSI) extension, not to base POSIX: with `-std=c17`, compile with `-D_XOPEN_SOURCE=700` (which also enables POSIX.1-2008). `-D_POSIX_C_SOURCE=200809L` alone leaves it undeclared.

## Further reading

- RFC 9110 (HTTP semantics) and RFC 9112 (HTTP/1.1 messages)
- MDN, HTTP overview: <https://developer.mozilla.org/en-US/docs/Web/HTTP/Overview>
- OWASP, Path Traversal: <https://owasp.org/www-community/attacks/Path_Traversal>
