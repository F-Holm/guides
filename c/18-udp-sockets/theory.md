# 18 · UDP sockets

## Goals

- Understand what UDP provides and what it does not.
- Send and receive datagrams with `sendto`/`recvfrom`, and use connected UDP sockets.
- Build reliability where you need it: timeouts, retries with backoff, request IDs, and idempotency.

## UDP vs TCP

| | TCP | UDP |
|-|-----|-----|
| Connection | yes (handshake) | no |
| Delivery | reliable, ordered | **may be lost, duplicated or reordered** |
| Boundaries | a byte stream (you frame it) | **message boundaries preserved**: one `sendto` = one datagram |
| Overhead | higher (state, acknowledgments, congestion control) | minimal |
| Used by | HTTP/1–2, SSH, databases | DNS, NTP, DHCP, games, VoIP, video, QUIC (HTTP/3) |

UDP is a thin layer over IP: ports plus a checksum. Anything else (retries, ordering, congestion control) is up to the application, if it needs it at all. For live audio, a late packet is useless anyway.

## The API

```c
int fd = socket(AF_INET6, SOCK_DGRAM, 0);
bind(fd, addr, addrlen);                       /* servers bind to a known port */

char buf[1500];
struct sockaddr_storage peer;
socklen_t plen = sizeof peer;
ssize_t n = recvfrom(fd, buf, sizeof buf, 0, (struct sockaddr *)&peer, &plen);
/* n is the size of ONE datagram; any part of it beyond sizeof buf is discarded */

sendto(fd, reply, reply_len, 0, (struct sockaddr *)&peer, plen);   /* answer whoever asked */
```

There is no `listen` and no `accept`: one socket talks to everybody, and the sender's address comes with each datagram.

### Connected UDP sockets

A client can `connect` a UDP socket. Nothing goes over the network: the kernel just remembers the destination. Then:

- `send`/`recv` work without addresses;
- datagrams from other addresses are filtered out;
- ICMP errors are reported (`recv` fails with `ECONNREFUSED` when nobody listens on the port).

## Datagram size

The theoretical maximum payload is 65,507 bytes over IPv4, but large datagrams are **fragmented** by IP, and losing any fragment loses the whole datagram. Stay below the path MTU: about **1,200 bytes** is a safe, common choice (it is what QUIC uses), and 512 bytes was the classic DNS limit.

## Timeouts

`recv` on UDP blocks forever if the reply is lost. Options:

```c
/* 1. A socket option */
struct timeval tv = {.tv_sec = 0, .tv_usec = 200000};
setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);   /* recv fails with EAGAIN/EWOULDBLOCK */

/* 2. poll (more flexible: also works with several sockets) */
struct pollfd p = {.fd = fd, .events = POLLIN};
int r = poll(&p, 1, 200);          /* 0 = timeout, > 0 = ready, < 0 = error */
```

## Reliability on top of UDP

Request/response protocols (DNS, NTP, your own) usually need:

1. **Request IDs**: every request carries a unique ID, and the response echoes it. Late responses to an earlier attempt can then be recognized and ignored.
2. **Retransmission with exponential backoff**: wait 200 ms, then 400, 800, 1600... and give up after N tries. Backoff avoids flooding a network that is already congested. Production systems also add random *jitter*.
3. **Idempotency**: a retry may reach the server even though only the *response* was lost, so the server executes the request **twice**:
   - `SET x 5` twice gives the same result: it is *idempotent*, and harmless to repeat.
   - `INCR x` twice is **not** idempotent: the counter is incremented twice.
   - Fix: the server keeps a small cache of recent `(client address, request ID) → response` entries and replays the cached response for duplicates (*at-most-once* execution).

## Simulating a bad network

Packet loss never happens on `localhost`, so simulate it:

- in the application: drop a random percentage of the datagrams you receive or send (`rand() % 100 < loss`);
- with Linux traffic control (needs root): `sudo tc qdisc add dev lo root netem loss 30%` (remove it with `sudo tc qdisc del dev lo root`).

## Broadcast and multicast (briefly)

- Broadcast: `setsockopt(fd, SOL_SOCKET, SO_BROADCAST, ...)` and send to `255.255.255.255` (IPv4 only, LAN only).
- Multicast: join a group (`IP_ADD_MEMBERSHIP` / `IPV6_JOIN_GROUP`). Used by mDNS, service discovery and streaming.

## Tools

```sh
nc -u -l 9000                  # UDP "server"
nc -u localhost 9000           # UDP "client": every line is one datagram
ss -ulnp                       # UDP sockets
sudo tcpdump -i lo -X udp port 9000
```

## Debugging tips

- Break on `recvfrom` and print the sender: `print *(struct sockaddr_in6 *)&peer` (gdb), or `p *(sockaddr_in6 *)&peer` (lldb).
- Log request IDs on both sides. Duplicates and reordering become visible immediately.
- `strace -e trace=sendto,recvfrom,poll ./client` shows the timeouts and retries.

## Common pitfalls

- Assuming every datagram arrives, or arrives in order.
- A receive buffer smaller than the datagram: the excess is silently truncated (`MSG_TRUNC` tells you).
- Retrying non-idempotent operations without deduplication.
- No timeout: the client hangs forever.
- Matching responses to requests by arrival order instead of by ID.

## Further reading

- `man 7 udp`, `man 2 recvfrom`, `man 2 poll`
- RFC 8085, *UDP Usage Guidelines*
- Beej's Guide, the "datagram sockets" section
