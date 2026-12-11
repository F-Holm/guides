# 19 · Exercise: an HTTP/1.1 file server

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18, `make` or `cmake` ≥ 3.25
- `curl` (downloads Asio on the first build; the tests use it as the HTTP client)
- Optional: `python3`, for the "naive client" experiment

```sh
sudo apt install build-essential clang cmake ninja-build curl gdb lldb   # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build curl gdb lldb           # Fedora
xcode-select --install && brew install cmake ninja curl                  # macOS
```

## Goal

Write `httpd`, an HTTP/1.1 server on Asio coroutines that:
- serves the files under a root directory;
- answers two small API routes;
- survives malformed and hostile requests.

Keep parsing and routing as pure functions over strings, so that most of the server is tested without a network.

## Requirements

1. **`http::parse_head(head, max_body) -> std::expected<Request, Error>`**:
   - **Request line**: exactly `METHOD SP target SP HTTP/x.y`. The method is a token. The target is in origin-form (starts with `/`), with its path percent-decoded and the query kept apart. Only `HTTP/1.0` and `HTTP/1.1` are accepted (`505` otherwise).
   - **Header names** are case-insensitive tokens, with no space before the colon; values are trimmed.
   - **Rejected with `400`**: folded lines, a missing or duplicate `Host` in HTTP/1.1, malformed or conflicting `Content-Length`, and bad `%` escapes or `%00`.
   - **Other refusals**: `Transfer-Encoding` gives `501`, and a body over `max_body` gives `413`.
2. **Connections**:
   - keep-alive by default in HTTP/1.1; `Connection: close` ends it;
   - HTTP/1.0 closes, unless it sends `Connection: keep-alive`;
   - pipelined requests are answered in order;
   - a connection idle for `-t` seconds (15 by default) is closed.
3. **Limits**:
   - a head over 16 KiB gives `431`; a body over 1 MiB gives `413`;
   - after an error from parsing, reply, then close with a lingering close (see the theory).
4. **Files**, for `GET` and `HEAD` (`405` with `Allow: GET, HEAD` otherwise):
   - `resolve(root, path)` never leaves the canonical root: `..`, `%2e%2e`, `//etc/passwd` and symlinks pointing outside all give `404`;
   - a directory without a trailing `/` gives `301` to the URL with `/`; with one, its `index.html`, or `404`;
   - `Content-Type` comes from the extension (`application/octet-stream` by default);
   - an `ETag` built from the size and the modification time; `If-None-Match` (including `W/` tags and `*`) gives `304` with no body;
   - files are streamed in 64 KiB chunks, never read whole into memory.
5. **API**:
   - `GET /api/stats` returns `{"connections": N, "requests": M}`;
   - `POST /api/echo` returns the body, with the request's `Content-Type`.
6. **Every response** has:
   - `Content-Length` (except `304`), a `Date` in IMF-fixdate, and `Server`;
   - `Connection: close` when the server will close the connection.

   `HEAD` sends the same headers as `GET`, and no body.
7. **`httpd [-H host] [-p port] [-r root] [-t idle-seconds] [-j threads] [-q]`**:
   - logs one line per request (`peer "request line" status`);
   - stops cleanly on `SIGINT`/`SIGTERM` (exercise 18).
8. Tests:
   - unit tests for the parser (every rule above), `percent_decode`, `mime_type`, `http_date`, `resolve` (on a temporary site with symlinks) and `handle`;
   - an end-to-end script that uses curl, and raw requests over `/dev/tcp` for what curl will not send.

## Example

```console
$ httpd -p 8080 -r www
serving /home/me/guides/cpp/19-http-server/solution/www on [::]:8080
```

```console
$ curl -i http://localhost:8080/docs/
HTTP/1.1 200 OK
ETag: "c3-bf9922572106aebf"
Content-Type: text/html; charset=utf-8
Content-Length: 195
Date: Fri, 11 Dec 2026 21:25:22 GMT
Server: httpd (C++ guide)

<!DOCTYPE html>
...
$ curl -o /dev/null -w '%{http_code} %{redirect_url}\n' http://localhost:8080/docs
301 http://localhost:8080/docs/
$ curl --path-as-is http://localhost:8080/../../etc/passwd
404 Not Found
$ curl http://localhost:8080/api/stats
{"connections": 6, "requests": 6}
```

Server log:

```
[::1]:51692 "GET /docs/ HTTP/1.1" 200
[::1]:51696 "GET /docs HTTP/1.1" 301
[::1]:51710 "GET /../../etc/passwd HTTP/1.1" 404
[::1]:51730 "GET /api/stats HTTP/1.1" 200
```

Open `http://localhost:8080/` in a browser, too. Then reload with the developer tools open: the stylesheet comes back as `304`.

## How to test

```sh
cd solution
make test                    # test_http (no network) + tests/cli.sh (a real server on a free port)
make MODE=asan test
make MODE=tsan test          # the CLI tests run the server with -j 2
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build
```

## Stretch goals

- **Chunked requests**: decode `Transfer-Encoding: chunked` bodies (with limits), instead of answering `501`.
- **Range requests**: `Range: bytes=0-99` gives `206 Partial Content` with `Content-Range`, which lets media players seek and downloads resume.
- **Directory listings** for directories without `index.html`. Escape file names in the HTML.
- **`Last-Modified` / `If-Modified-Since`**, next to the ETag.
- **gzip**: compress text files when the request has `Accept-Encoding: gzip`, with zlib, and add `Vary: Accept-Encoding`.
- **A fuzzer**: feed random and mutated heads to `parse_head` with libFuzzer (`clang++ -fsanitize=fuzzer,address`), and fix what it finds.
- **The naive client**: reproduce the lingering-close experiment from the theory. Write a client that sends a 2 MB body before reading, run it against a build without `lingering_close`, and compare.
