# 19 · An HTTP/1.1 server

## Goals

- Read and write HTTP/1.1 messages correctly: framing, headers, persistent connections, `HEAD`.
- Parse untrusted input defensively, with limits, and report errors with `std::expected`.
- Serve files without letting a URL escape the site's root.
- Support conditional requests (`ETag`, `304`), stream large files, and close connections correctly.

[C exercise 20](../../c/20-http-server/theory.md) builds a minimal server with blocking sockets. This one builds a more complete server on the Asio coroutines of exercise 18. It separates parsing and routing, which are pure functions over strings and easy to test, from the network code.

## The message format

A request is a **head** (a request line and header fields, each ending in CRLF, then an empty line), then an optional **body**:

```
GET /docs/notes%20and%20links.txt HTTP/1.1\r\n       request line: method, target, version
Host: localhost:8080\r\n                              header fields: name ":" value
Accept: */*\r\n
\r\n                                                  empty line: end of the head
```

A response has the same shape, with a status line:

```
HTTP/1.1 200 OK\r\n
ETag: "c3-bf9922572106aebf"\r\n
Content-Type: text/html; charset=utf-8\r\n
Content-Length: 195\r\n
Date: Fri, 11 Dec 2026 21:25:22 GMT\r\n
Server: httpd (C++ guide)\r\n
\r\n
<!DOCTYPE html>...                                    exactly 195 bytes of body
```

- **Framing.** TCP is a byte stream (exercise 17), so the receiver must know where a message ends. The head ends at the first empty line. The body is exactly `Content-Length` bytes, or a sequence of chunks with `Transfer-Encoding: chunked`. This server reads `Content-Length` bodies only, and answers `501 Not Implemented` to chunked requests. Its own responses always know their length.
- Header names are **case-insensitive** (`content-length` is `Content-Length`); values have optional whitespace around them.
- **HTTP/1.1 requires exactly one `Host` header**, because one address may serve many sites.

## Parsing untrusted input

Every byte comes from someone you do not know. The parser returns either a request or the status to answer with:

```cpp
struct Error { int status; std::string message; };
std::expected<Request, Error> parse_head(std::string_view head, std::size_t max_body);

auto req = parse_head(head, options.max_body);
if (!req) {
    reply = error_response(req.error().status);     // 400, 413, 501 or 505, then close the connection
}
```

The rules that matter for security, not just correctness:

| Input | Answer | Why |
|-------|--------|-----|
| a head over 16 KiB | `431` | bound the memory one client can make us use |
| a body over 1 MiB | `413`, before reading it | the same |
| `Name : value` (space before the colon), folded lines | `400` | proxies and servers that parse these differently allow **request smuggling** |
| two different `Content-Length` values | `400` | the same: where does this request end? |
| a malformed `%` escape, or `%00` | `400` | a NUL truncates paths in C APIs |
| `HTTP/2.0`, `HTTP/1.2` | `505` | a version we do not speak |

After a malformed head, the server cannot know where the next request starts, so it closes the connection.

## Persistent connections and pipelining

HTTP/1.1 keeps the connection open for more requests, unless either side sends `Connection: close`. HTTP/1.0 closes after each response, unless the request says `Connection: keep-alive` (and then the response must say so too). A client may also **pipeline**: send several requests before reading any response. The server must answer them in order, and must not discard bytes that arrived after the current request:

```cpp
std::string buffer;   // survives across requests on this connection
auto [ec, head_size] = co_await asio::async_read_until(socket, asio::dynamic_buffer(buffer, max_head),
                                                       "\r\n\r\n", asio::cancel_after(idle, use_tuple));
// ... read the body, handle, respond ...
buffer.erase(0, head_size + content_length);   // what remains is the start of the next request
```

`async_read_until` may read past the delimiter. `head_size` tells where the head ends, and the extra bytes stay in `buffer`.

`HEAD` is `GET` without the body: the same status and headers, `Content-Length` included.

## Serving files safely

The URL path names a file under the site's root. Get this wrong and `GET /../../etc/passwd` serves any file on the machine. The steps in `resolve()`:

1. **Decode first, then check.** `%2e%2e` is `..`. Checking the raw target and decoding afterwards lets an attacker through.
2. **Make the path relative.** `root / "/etc/passwd"` is `"/etc/passwd"`: `operator/` with an absolute right side replaces the left side. A URL `//etc/passwd` becomes `/etc/passwd` after removing one `/`, so check `has_root_path()` on the relative path.
3. **Reject `..`.** `lexically_normal()` resolves `a/../b`, but keeps a leading `..` (`../secret`).
4. **Follow symlinks, then compare.** A symlink inside the root may point outside it. `weakly_canonical` resolves it, and the result must still start with the (canonical) root, compared component by component (`std::ranges::mismatch`), not as a string: `/srv/www-old` starts with the string `/srv/www`.

Refused paths get `404`, not `403`, so that the server does not confirm what exists outside its root.

A directory URL without a trailing slash gets `301 Moved Permanently` to the same URL with `/`. Otherwise, the relative links in its `index.html` would resolve against the parent directory.

The `Content-Type` comes from the extension, with `application/octet-stream` as the safe default. Browsers decide whether to render, run or download based on it.

## Conditional requests

The server sends a validator, an `ETag`, with each file. A client with a cached copy asks "only if it changed":

```
GET /style.css HTTP/1.1
If-None-Match: "7e-bf99225720c9a5be"
```

If the tag still matches, the answer is `304 Not Modified`, with no body. The ETag here combines the size and the modification time:

```cpp
const auto ticks = static_cast<std::uint64_t>(mtime.time_since_epoch().count());
return std::format("\"{:x}-{:x}\"", size, ticks);
```

The cast is there because `std::filesystem::file_time_type` has an unspecified epoch. libstdc++'s lies in the future, so the count is **negative**: the first version of this code produced tags like `"1e4--4066dda8df73633f"`.

## Streaming

Reading a whole file into a string before sending it makes memory use proportional to the file size, and the number of concurrent downloads. Instead, the session sends the head, then the file in 64 KiB chunks, each written before the next is read. A slow client then simply slows down its own coroutine, because `async_write` completes only when the kernel has accepted the data.

## Closing a connection correctly

When the server refuses a request whose body is still arriving (a `413` sent before reading the body), it must not simply close the socket. Closing with unread data makes the kernel send a **reset** (RST): the client's writes fail, and it may never read the response. RFC 9112 (section 9.6) describes this. The fix is a "lingering close":

```cpp
socket.shutdown(tcp::socket::shutdown_send, ec);    // the client sees the end of our response
while (!ec && before_deadline)                      // then discard what it still sends, for up to 2 s
    std::tie(ec, n) = co_await socket.async_read_some(asio::buffer(sink), asio::cancel_after(2s, use_tuple));
```

Measured against a client that sends its whole 2 MB body before reading:
- **without it**: the client's `send` failed with `Broken pipe` (this client still managed to read the `413`; many HTTP clients give up at the write error);
- **with it**: the client sent everything and read the `413`.

curl showed no difference, because it reads a response that arrives early, while it is still uploading.

## The `Date` header

An origin server with a clock must send `Date`, in the IMF-fixdate format, always in GMT. C++20's `<chrono>` formatting does it in one line:

```cpp
std::format("{:%a, %d %b %Y %H:%M:%S} GMT", std::chrono::floor<std::chrono::seconds>(system_clock::now()));
// "Fri, 11 Dec 2026 21:25:22 GMT"
```

## Testing an HTTP server

| Tool | Use |
|------|-----|
| `curl -i URL` | the status, the headers and the body |
| `curl -I URL` | a `HEAD` request |
| `curl -v URL1 URL2` | the conversation; whether the connection was reused (`Reusing existing http: connection`) |
| `curl --path-as-is URL` | sends `..` as is (curl normally removes it) |
| `curl --data-binary @file URL` | a `POST` body, byte for byte |
| `curl -H 'If-None-Match: "tag"' URL` | conditional requests |
| `exec 3<>/dev/tcp/HOST/PORT; printf '...' >&3; cat <&3` | raw bytes: malformed requests, pipelining, HTTP/1.0 |

Raw requests matter because curl never sends broken HTTP, and attackers do.

## Debugging tips

- **The access log** (one line per request: peer, request line, status) is the first thing to read. Note how one peer port with several lines means a reused connection:

  ```
  [::1]:51742 "GET / HTTP/1.1" 200
  [::1]:51742 "GET /style.css HTTP/1.1" 200
  ```
- **Break on one kind of request only**, with a condition. `$_streq` is a gdb convenience function, and `_M_dataplus._M_p` is the character pointer inside libstdc++'s `std::string`:

  ```console
  (gdb) break http::handle if $_streq(req.path._M_dataplus._M_p, "/api/echo")
  (gdb) run -p 8181 -r www -q
  Breakpoint 1, http::handle (req=..., options=..., stats=...) at src/handler.cpp:117
  (gdb) print req.headers
  $3 = std::vector of length 5, capacity 8 = {{name = "Host", value = "127.0.0.1:8181"}, {name = "User-Agent", value = "curl/8.18.0"}, ...}
  ```

  In lldb, `-c 'req.path == "/api/echo"'` fails: `operator==` for `std::string` is a template that the program never instantiated with those arguments, and lldb then stops at **every** hit ("error evaluating condition"). Call a C function instead:

  ```console
  (lldb) breakpoint set -n http::handle -c '(int)strcmp(req.path._M_dataplus._M_p, "/api/echo") == 0'
  (lldb) frame variable req.method req.path req.body
  (std::string) req.method = "POST"
  (std::string) req.path = "/api/echo"
  (std::string) req.body = "hi"
  ```
- **Pure functions first.** Most HTTP bugs are in parsing and routing. `parse_head` and `handle` take strings and return values, so a failing case becomes a one-line unit test, with no network and no debugger.
- **The client gives up?** `curl -v` shows what it sent and received, and `curl: (52) Empty reply from server` means the server closed without answering. (That is what curl prints when you kill the server at a breakpoint.)

## Common pitfalls

- Treating one `read` as one request: heads arrive in pieces, and several requests can arrive at once.
- Forgetting `Content-Length`, or sending a wrong one: the client waits forever, or reads part of the next response as this body.
- Accepting a lenient syntax (spaces, folded lines, duplicate lengths) that another server in front of you parses differently.
- Path checks on the raw target, string-prefix comparisons, or `root / path` with an absolute path.
- Reading whole files into memory, or blocking the event loop on huge disk reads.
- Closing right after an error response while the client is still sending.

## Further reading

- RFC 9110 (*HTTP Semantics*) and RFC 9112 (*HTTP/1.1*): message syntax, persistence, section 9.6 on tear-down
- OWASP: *Path Traversal*; PortSwigger: *HTTP request smuggling*
- MDN: *HTTP conditional requests*, *HTTP caching*
