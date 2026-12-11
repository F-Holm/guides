# 17 · TCP sockets

## Goals

- Understand the BSD sockets API and the life cycle of a TCP connection.
- Write protocol-independent (IPv4/IPv6) clients and servers with `getaddrinfo`.
- Handle partial sends and receives, and design message framing.
- Inspect connections with `ss`, `nc` and `tcpdump`.

## TCP in one paragraph

TCP gives you a reliable, ordered, bidirectional **byte stream** between two endpoints, each identified by an IP address and a port. It handles retransmission, ordering and flow control. It does **not** preserve message boundaries: two `send` calls of 10 bytes may arrive as one `recv` of 20 bytes, or as three reads of 7, 7 and 6 bytes. Your protocol must define where messages start and end.

## The life cycle

```
        server                                   client
  socket()                                 socket()
  bind(addr:port)
  listen(backlog)
  accept() ── blocks ──────────────────── connect(server addr:port)
     │  returns a NEW socket for this client       │
  recv()/send()  ◀──────── bytes ───────▶   send()/recv()
  close()                                  close()
```

The listening socket only accepts connections. Each `accept` returns a separate, connected socket.

## Addresses and byte order

```c
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

struct sockaddr_in a4 = {0};
a4.sin_family = AF_INET;
a4.sin_port = htons(8080);                       /* host-to-network short: big-endian */
inet_pton(AF_INET, "127.0.0.1", &a4.sin_addr);

char text[INET6_ADDRSTRLEN];
inet_ntop(AF_INET, &a4.sin_addr, text, sizeof text);
```

Multi-byte numbers in protocol headers are sent in **network byte order** (big-endian): `htons`, `htonl`, `ntohs`, `ntohl`. `struct sockaddr_storage` is large enough to hold any address family. Use it for `accept` and `recvfrom`.

## `getaddrinfo`: protocol-independent code

Never hard-code IPv4. `getaddrinfo` resolves names and services into a list of candidate addresses:

```c
#include <netdb.h>

struct addrinfo hints = {0}, *res;
hints.ai_family = AF_UNSPEC;          /* IPv4 or IPv6 */
hints.ai_socktype = SOCK_STREAM;      /* TCP */
int rc = getaddrinfo("example.com", "80", &hints, &res);
if (rc != 0) {
    fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(rc));   /* not errno! */
}

int fd = -1;
for (struct addrinfo *ai = res; ai != NULL; ai = ai->ai_next) {   /* try each address */
    fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
    if (fd < 0) continue;
    if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0) break;      /* connected */
    close(fd);
    fd = -1;
}
freeaddrinfo(res);
```

For a server, pass `hints.ai_flags = AI_PASSIVE` and `NULL` as the host, to get the wildcard address (all interfaces).

## A minimal server

```c
int one = 1;
int lfd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);  /* rebind quickly after a restart */
bind(lfd, ai->ai_addr, ai->ai_addrlen);
listen(lfd, SOMAXCONN);

for (;;) {
    struct sockaddr_storage peer;
    socklen_t len = sizeof peer;
    int cfd = accept(lfd, (struct sockaddr *)&peer, &len);
    if (cfd < 0) { if (errno == EINTR) continue; perror("accept"); continue; }
    handle(cfd);
    close(cfd);
}
```

`getnameinfo(&peer, len, host, sizeof host, serv, sizeof serv, NI_NUMERICHOST | NI_NUMERICSERV)` formats the peer's address for logging.

**Dual stack**: an IPv6 socket with `IPV6_V6ONLY` set to 0 also accepts IPv4 clients (as `::ffff:127.0.0.1`).

## `send` and `recv`

```c
ssize_t n = recv(fd, buf, sizeof buf, 0);   /* > 0: bytes read; 0: the peer closed; < 0: error */
ssize_t m = send(fd, buf, len, 0);          /* may send FEWER bytes than len */
```

As with files (exercise 10), loop until everything is sent (`send_all`), and loop until you have received the number of bytes you need (`recv_all`, or `MSG_WAITALL`).

### `SIGPIPE`

Writing to a connection the peer has closed raises `SIGPIPE`, which kills the process. Servers either `signal(SIGPIPE, SIG_IGN)` and handle `EPIPE`, or pass `MSG_NOSIGNAL` to `send` (Linux; macOS uses the `SO_NOSIGPIPE` socket option instead).

## Framing: where does a message end?

1. **A delimiter**: newline-terminated text lines (HTTP headers, SMTP, Redis' inline commands). Simple, but you need to scan for the delimiter and handle lines split across reads.
2. **A length prefix**: `[u32 length, big-endian][payload]`. Binary-safe and efficient. **Validate the length** against a maximum before allocating or reading: it comes from the network and may be malicious.
3. **Fixed size**: every message has the same length.

```c
int send_frame(int fd, const void *data, uint32_t len) {
    uint32_t be = htonl(len);
    if (send_all(fd, &be, 4) != 0) return -1;
    return send_all(fd, data, len);
}
```

## Closing

- `close(fd)` releases the descriptor; the kernel then finishes sending the buffered data.
- `shutdown(fd, SHUT_WR)` sends EOF but keeps reading: a *half-close* ("I'm done sending, give me the rest of your answer").
- The side that closes first goes through the `TIME_WAIT` state for a while. That is why servers set `SO_REUSEADDR`.

## Serving several clients

An iterative server handles one client at a time. Options for concurrency:

- **fork per connection**: simple and isolated (the child handles the client; the parent goes back to `accept`, and reaps children on `SIGCHLD`);
- **a thread per connection**, or a thread pool (exercise 16);
- **an event loop** with `poll`/`epoll`: one thread, many sockets (exercise 19).

## Tools

```sh
nc -l 8080                    # a quick TCP server       nc localhost 8080   # a quick client
ss -tlnp                      # listening TCP sockets with their processes (netstat on macOS)
ss -tnp state established     # live connections
sudo tcpdump -i lo -A port 8080   # see the bytes on the wire
```

## Debugging tips

- Run the server under gdb/lldb and the client in another terminal. Break on `accept` or `recv`, and print `buf` with `x/32xb buf` (gdb) or `memory read -c 32 buf` (lldb).
- `strace -f -e trace=network ./server` shows every socket call, with its arguments and errors (`ECONNREFUSED`, `EADDRINUSE`).
- "Address already in use": another process is listening there (`ss -tlnp`), or `SO_REUSEADDR` is missing.

## Common pitfalls

- Assuming one `send` equals one `recv`.
- Trusting length fields from the network.
- Forgetting `htons` on the port (port 8080 becomes 36895).
- Using `errno` for `getaddrinfo` errors (use `gai_strerror`).
- Not handling `recv` returning 0.
- Leaking client sockets in the parent process after `fork`.

## Further reading

- *Beej's Guide to Network Programming*: <https://beej.us/guide/bgnet/>
- `man 7 socket`, `man 7 tcp`, `man 3 getaddrinfo`, `man 2 accept`
- *UNIX Network Programming, Volume 1* (Stevens)
