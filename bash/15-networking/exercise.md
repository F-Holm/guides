# 15 · Exercise: a web server in Bash

## Dependencies

- `bash` ≥ 5, `curl`
- OpenBSD's `nc`, `socat` and `ss`: `sudo apt install netcat-openbsd socat iproute2` (Debian/Ubuntu), `sudo dnf install netcat socat iproute` (Fedora). macOS has no `ss`: use the dev container
- `bats`: `sudo apt install bats` (Debian/Ubuntu), `sudo dnf install bats` (Fedora)

## Goal

Write a client and a server of HTTP, only with Bash and `nc`, and two tools that are useful every day.

## Requirements

1. **`wait-for.sh HOST PORT [SECONDS]`** waits until the port accepts connections, 10 seconds by default. If it does not happen, the code is 1.

2. **`http-get.sh [-i] URL`**, without `curl`, with `/dev/tcp`:
   - it writes the body on stdout, byte by byte as it arrived, also if it is binary. With `-i`, before it, the status and the headers;
   - the code is 0 for a status 2xx, 1 for another, 2 for a URL that is not `http://`, and 3 if it cannot connect, or the answer is not HTTP.

   ```console
   $ ./http-get.sh -i http://127.0.0.1:8080/
   HTTP/1.0 200 OK
   Content-Type: text/html; charset=utf-8
   Content-Length: 6
   Connection: close

   hello
   ```

3. **`handler.sh FOLDER`** reads an HTTP request from stdin, and writes the answer on stdout:
   - `GET` and `HEAD` of the files in the folder, with `Content-Type` and `Content-Length`. For a folder, its `index.html`;
   - `%20` and the rest are decoded, and what comes after `?` is ignored;
   - 400 for what is not HTTP, 404 for what does not exist, 408 if the request does not arrive in 5 seconds, and 501 for other methods;
   - **nothing outside the folder** can be read: not with `..`, nor `%2e%2e`, nor links;
   - it logs a line on stderr for each request.

4. **`server.sh PORT FOLDER`** serves the folder on `127.0.0.1`, with `nc` and your handler, one request at a time. With TERM or Ctrl-C it stops at once, and no process is left over. If the port is in use, the code is 1.

5. **`check-urls.sh`** reads URLs from stdin, without the comments (`#`) and the empty lines, and checks them with `curl`, 8 at a time:

   ```console
   $ ./check-urls.sh < urls.txt; echo "code $?"
   200          11 ms  http://127.0.0.1:8090/
   404           7 ms  http://127.0.0.1:8090/nosuch
   curl:7        0 ms  http://127.0.0.1:9/
   curl:6        0 ms  http://nosuch.invalid/
   code 1
   ```

## How to check it

```console
$ DIR=~/scratch bats /path/to/guides/bash/15-networking/solution/networking.bats
networking.bats
 ✓ handler: an exact answer
 ✓ handler: paths
 ✓ handler: nothing outside the folder
 ✓ handler: the request is never code
 ✓ handler: wrong requests
 ✓ server: several requests, and a binary file
 ✓ server: stops at once, and leaves nothing listening
 ✓ server: the port is in use
 ✓ http-get: the request and the body
 ✓ http-get: -i, and another status
 ✓ http-get: no answer, not HTTP, and wrong uses
 ✓ wait-for: a port that opens later
 ✓ wait-for: never
 ✓ check-urls

14 tests, 0 failures
```

The references are in [`solution/`](solution). Try yours with a browser too.

## Questions

1. Why does `http-get.sh` ask with `HTTP/1.0`? Change it to 1.1, and ask a real server for a page.
2. Serve the folder with `socat` and your `handler.sh`. What can it do that `server.sh` cannot?
3. What would happen in `handler.sh` if the check of the folder were `[[ $file == "$root"* ]]`, without the `/`? Think of a folder `www-private`.
4. The log prints the path that the client sent. What could a client do to your terminal with it? (See `printf '%q'`.)

## Stretch goals

- If a folder has no `index.html`, answer with a list of its files. Careful with names such as `<b>.txt`.
- Accept `Range: bytes=0-99`, with the status 206.
- Let `http-get.sh` accept `https://`, with `openssl s_client`.
