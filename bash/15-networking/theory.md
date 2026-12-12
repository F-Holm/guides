# 15 · Networking

## Goals

- Use `curl` in scripts, without ignoring its errors.
- Open connections from Bash with `/dev/tcp`.
- Read and write HTTP by hand.
- Write a tiny server with `nc` or `socat`.

## `curl`

By default, `curl` is made for a person. In a script, use these options:

| | |
|---|---|
| `-f`, `--fail` | a status of 400 or more is a failure, code 22. Otherwise, a 404 is a success! |
| `-sS` | no progress bar, but show the errors |
| `-L` | follow redirections |
| `-o FILE`, `-O` | save to a file; with the name of the URL |
| `--connect-timeout 5`, `--max-time 60` | by default, it can wait for ever |
| `--retry 3` | try again after temporary failures |
| `-H 'Name: value'` | a header |
| `--json '{"a": 1}'` | POST of some JSON |
| `--data-urlencode "q=$text"` | a form, with the characters escaped. With `-G`, in the URL |
| `-v` | show the request (`>`) and the answer (`<`) |
| `-w '%{http_code} %{time_total}\n'` | data of the transfer at the end |

```console
$ curl -fsS http://127.0.0.1:8082/; echo "code $?"
curl: (22) The requested URL returned error: 404
code 22
$ curl -sS http://127.0.0.1:9/; echo "code $?"
curl: (7) Failed to connect to 127.0.0.1 port 9 after 0 ms: Could not connect to server
code 7
```

Code 6 is a name that does not exist, 7 is a refused connection, 28 a timeout, and 60 a certificate that is not valid. Never "solve" the last one with `-k`.

Do not put tokens in the command line, where `ps` shows them. `curl -H @file` reads the headers from a file.

### `curl ... | bash`

If the connection is cut, half a script runs. Download to a file, check its hash (exercise 16), and then run it.

## HTTP is text

```console
$ curl -sv http://127.0.0.1:8080/nosuch 2>&1 | grep '^[<>]'
> GET /nosuch HTTP/1.1
> Host: 127.0.0.1:8080
> User-Agent: curl/8.18.0
> Accept: */*
>
< HTTP/1.0 404 Not Found
< Content-Type: text/plain
< Content-Length: 14
< Connection: close
<
```

A first line, headers, an empty line, and the body. Lines end with `\r\n`. When you read them with Bash, remove the `\r`: `${line%$'\r'}`.

## `/dev/tcp`

Bash connects when you redirect to `/dev/tcp/HOST/PORT`. The file does not exist: it is syntax of Bash.

```sh
exec 3<> /dev/tcp/127.0.0.1/8080               # open, for reading and writing
printf 'GET / HTTP/1.0\r\nHost: x\r\n\r\n' >&3
cat <&3
exec 3>&-                                      # close
```

The commonest use is to see if a port answers:

```console
$ timeout 1 bash -c ': <> /dev/tcp/127.0.0.1/9' 2> /dev/null; echo "code $?"
code 1
```

It has no TLS. For that, `openssl s_client -quiet -connect host:443`.

## `nc`, the Swiss army knife

```sh
nc -zv host 22                     # does the port answer?
nc -l 8080                         # listen, print what arrives, and send what you type
nc -l 9000 > file                  # receive a file...
nc -N host 9000 < file             # ...and send it
```

There are several programs with that name. These options are those of OpenBSD's, the one in Ubuntu. In it, two `nc -l` can listen on the same port at the same time, without any error, and the connections are shared out between them.

### A server with `nc`

`nc` writes on stdout what arrives, and sends what it reads from stdin. A program in the middle needs both, in a circle. A pipeline has only one direction, so you need named pipes, created with `mkfifo`:

```sh
mkfifo request answer
while true; do
    nc -l -N 127.0.0.1 8080 < answer > request &
    ./handler.sh > answer < request
    wait
done
```

**Opening** a FIFO waits until the other end is open too. Redirections go from left to right. If `handler.sh` opened `request` first, it would wait for `nc`, which would be waiting for it in `answer`: a deadlock.

### `socat`

`socat` connects any two things. With `fork`, it starts a process for each connection:

```sh
socat TCP-LISTEN:8080,bind=127.0.0.1,fork,reuseaddr EXEC:./handler.sh
```

This is the old idea of `inetd`, and of the sockets of systemd: a program that only uses stdin and stdout can be a network server. And it can be tested without a network.

## Who is listening?

```console
$ ss -ltnp
State  Recv-Q Send-Q Local Address:Port Peer Address:PortProcess
LISTEN 0      1          127.0.0.1:8080      0.0.0.0:*    users:(("nc",pid=42,fd=3))
```

`-l` listening, `-t` TCP, `-n` numbers, `-p` processes. `127.0.0.1` accepts only connections from this computer, and `0.0.0.0`, from all the networks.

For names: `dig +short example.com` asks the DNS, and `getent hosts example.com` does what programs do, including `/etc/hosts`.

## Data from the network

What arrives has been chosen by another person, and may want to harm you.

- Never `eval`, nor text inside the code of `bash -c`. Pass it as an argument.
- Put a limit of time on each `read` (`-t`), and one on the number of lines.
- A path can contain `..`, or `%2e%2e`. Decode it, solve it with `realpath`, and then check that it is still inside.
- Binary data does not fit in a variable: Bash loses the bytes with a 0. Use `cat`, not `read`.

## Debugging tips

- `curl -v`, and `curl --trace-ascii -` for all the bytes.
- `nc -l 8080` as the server, to see exactly what a client sends. `| cat -A` shows the `\r` as `^M`.
- `sudo tcpdump -i lo -A port 8080`.

## Common pitfalls

- `curl` without `-f`: the page of the error ends in your file.
- `localhost` can be `::1` (IPv6), and your server can be listening only on `127.0.0.1`.
- A script that starts a server, and connects at once. Wait until the port answers.

## Further reading

- `man curl`, "EXIT CODES"; `man nc`, `man socat`, `man ss`
- `man bash`, "REDIRECTION"; [everything.curl.dev](https://everything.curl.dev)
