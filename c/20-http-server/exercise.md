# 20 · Exercise: `httpd`, a static file server

## Dependencies

- `make` or `cmake`, `gcc` or `clang`, and POSIX threads
- `curl` and `netcat-openbsd` for testing. Optional: `apache2-utils` (for `ab`).

```sh
sudo apt install curl netcat-openbsd apache2-utils     # Debian/Ubuntu
sudo dnf install curl nmap-ncat httpd-tools            # Fedora
```

## Goal

Serve a directory over HTTP/1.1, correctly enough for browsers, `curl` and load testers, and safely enough to expose to untrusted clients on a local network.

## Requirements

1. `httpd [-p PORT] [-t THREADS] <docroot>` (defaults: port 8080, 4 threads). The document root is resolved once with `realpath`.
2. **Concurrency**: the main thread accepts connections and pushes them into exercise 16's bounded queue (capacity 64); `THREADS` workers serve them.
3. **Request parsing**:
   - Read until `\r\n\r\n`, at most 8 KiB of headers (→ 431 if exceeded).
   - The request line has exactly three parts. A method other than `GET`/`HEAD` → 405 with `Allow: GET, HEAD`. A version other than `HTTP/1.0` or `HTTP/1.1` → 505. A target longer than 2 KiB → 414.
   - HTTP/1.1 requests without `Host` → 400. Any request with a body (`Content-Length` > 0, or `Transfer-Encoding`) → 413, then close.
   - Percent-decode the path, strip the query string, reject `%00`, invalid escapes, and any `..` segment (→ 400 or 403).
4. **Responses**:
   - Files: 200 with `Content-Type` (from the extension table), `Content-Length`, `Date`, `Server: httpd-c/1.0`, and `Connection`. `HEAD` sends the same headers and no body.
   - A directory without a trailing `/` → 301 with `Location: /dir/`. A directory with one → serve its `index.html`, or 404.
   - After `realpath`, the file must still be inside the root, or 403 (this blocks symlink escapes).
   - Error responses have a small HTML body, and a correct `Content-Length`.
5. **Keep-alive**: HTTP/1.1 keeps the connection open unless the client sends `Connection: close`; HTTP/1.0 closes it unless the client sends `Connection: keep-alive`. A connection is closed after 100 requests or after 5 seconds idle (`SO_RCVTIMEO`). Pipelined requests in the same buffer are all served, in order.
6. **Logging**: one line per request on `stderr`: `127.0.0.1 "GET /index.html HTTP/1.1" 200 1534`.
7. `tests/http_test.sh` checks every rule above with `curl` and `nc`.

## Example

```
$ ./build/release/httpd -p 8080 tests/www &
$ curl -i http://localhost:8080/hello%20world.txt
HTTP/1.1 200 OK
Server: httpd-c/1.0
Date: Thu, 10 Dec 2026 21:04:05 GMT
Content-Type: text/plain; charset=utf-8
Content-Length: 12
Connection: keep-alive

hello world
$ curl -s -o /dev/null -w '%{http_code}\n' --path-as-is http://localhost:8080/../../etc/passwd
403
$ ab -k -n 20000 -c 50 http://127.0.0.1:8080/ | grep 'Requests per second'
```

## Stretch goals

- `If-Modified-Since` / `Last-Modified` → 304 Not Modified.
- `Range: bytes=a-b` → 206 Partial Content (needed for video seeking).
- Serve files with `sendfile` on Linux, and measure the difference with `ab`.
- Directory listings, when there is no `index.html` (escape the HTML in file names!).
