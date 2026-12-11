# 18 · Exercise: a reliable key–value service over UDP

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))
- Optional: `netcat-openbsd`, `tcpdump`

## Goal

Build a UDP key–value store, and a client that stays correct when packets are lost: request IDs, timeouts, retries with exponential backoff, and server-side deduplication for operations that are not idempotent.

## Protocol

One request or response per datagram, with a payload of at most 1,200 bytes:

```
byte 0     version = 1
byte 1     type: requests 0x01 PING, 0x02 GET, 0x03 SET, 0x04 INCR
                 responses 0x81 OK, 0x82 NOT_FOUND, 0x83 ERROR
bytes 2-5  request id (u32, network byte order); the response echoes it
bytes 6-   payload, as text: GET "key" | SET "key value" | INCR "key" | PING ""
           responses: the value ("PONG" for PING, the new value for SET/INCR, an error message)
```

Keys are at most 64 bytes, values at most 256. The server stores up to 1,024 keys. `INCR` on a key that does not exist creates it at 0 first. `INCR` on a value that is not an integer returns `ERROR`.

## Requirements

1. `udpkv-server [-l LOSS] <port>`:
   - One dual-stack UDP socket (as in exercise 17).
   - `-l LOSS` drops that percentage of incoming datagrams **and** of outgoing responses at random, to simulate a bad network.
   - Malformed datagrams (too short, wrong version, unknown type) are ignored, but counted and logged.
   - **Deduplication**: the server keeps the last 256 `(client address, request id) → response` entries in a ring buffer. A repeated request gets the cached response back **without executing it again**.
2. `udpkv <host> <port> <command> [args...]` (for example `udpkv localhost 9000 INCR visits`):
   - Uses a **connected** UDP socket.
   - Picks a random request ID.
   - Sends the request and waits with `poll`: 200 ms the first time, doubling after each timeout (200, 400, 800, 1600, 3200 ms, capped at 3200), for 5 attempts. `-n ATTEMPTS` and `-t MS` (the first timeout) override the defaults. Retransmits the **same** request ID each time.
   - Ignores responses with a different ID (late answers to something else).
   - Prints the value. Exit status: 0 for OK, 1 for NOT_FOUND or ERROR, 2 when every attempt timed out. With `-v`, prints each attempt to `stderr`.
3. A test script `tests/loss.sh` starts the server with `-l 30`, runs `INCR counter` 200 times sequentially, and checks that the final value is **exactly 200**. Without deduplication it usually is not: try it.
   - With 30% loss in each direction, one attempt succeeds only 0.7 × 0.7 = 49% of the time, so 5 attempts still fail about 3.5% of the time, and a timed-out `INCR` leaves the counter in an *unknown* state. The test therefore uses `-n 20 -t 20` (short timeouts are fine on localhost). Working out this kind of calculation is part of designing a retry policy.

## Example

```
$ ./build/release/udpkv-server -l 30 9000 &
$ ./build/release/udpkv localhost 9000 SET greeting hello
hello
$ ./build/release/udpkv -v localhost 9000 GET greeting
attempt 1 (id 2913562011): timeout after 200 ms
attempt 2 (id 2913562011): ok
hello
$ ./build/release/udpkv localhost 9000 GET nope; echo $?
not found
1
$ ./tests/loss.sh build/release
counter = 200 after 200 INCRs with 30% loss: OK
```

## Stretch goals

- Add random jitter (±20%) to the backoff.
- Add `DEL`, and think about it: is it idempotent?
- Expire dedup entries after 10 seconds instead of keeping a fixed number of them.
- Replace the in-app loss with `tc netem`, and compare.
