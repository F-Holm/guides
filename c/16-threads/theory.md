# 16 · Threads

## Goals

- Create and join POSIX threads.
- Understand data races, and prevent them with mutexes, condition variables and atomics.
- Build a thread-safe bounded queue and a worker pool, the backbone of most concurrent servers.
- Avoid deadlocks, and debug multithreaded programs.

## Threads vs processes

Threads of the same process share memory, file descriptors and signal handlers. Each has its own stack and registers. Sharing makes communication cheap, but every shared, mutable variable needs synchronization.

```c
#include <pthread.h>       /* compile and link with -pthread */

static void *worker(void *arg) {
    int id = *(int *)arg;
    printf("hello from thread %d\n", id);
    return NULL;           /* or a pointer the joiner receives */
}

int main(void) {
    pthread_t t[4];
    int ids[4];                                  /* one slot per thread: not a shared loop variable! */
    for (int i = 0; i < 4; i++) {
        ids[i] = i;
        pthread_create(&t[i], NULL, worker, &ids[i]);
    }
    for (int i = 0; i < 4; i++) {
        pthread_join(t[i], NULL);                /* wait, and free the thread's resources */
    }
}
```

pthread functions return an error number directly (`0` on success). They do **not** set `errno`.

A thread must be either joined or detached (`pthread_detach`). Otherwise its resources leak, like a zombie process.

## Data races

```c
static long counter = 0;
static void *inc(void *arg) {
    for (int i = 0; i < 1000000; i++) {
        counter++;               /* load, add, store: three steps, not atomic */
    }
    return NULL;
}
```

With 4 threads, the result is usually far below 4,000,000: increments are lost when threads interleave. Formally this is a **data race** (two threads access the same memory, at least one writes, and nothing synchronizes them), and data races are **undefined behavior**. ThreadSanitizer (exercise 25) finds them.

## Mutexes

```c
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

pthread_mutex_lock(&lock);
counter++;                       /* critical section: one thread at a time */
pthread_mutex_unlock(&lock);
```

- Keep critical sections short. Never do slow I/O while holding a lock if you can avoid it.
- Dynamically created mutexes use `pthread_mutex_init` / `pthread_mutex_destroy`.
- `pthread_rwlock_t` allows many readers *or* one writer.

## Condition variables

A condition variable lets a thread **sleep until a condition becomes true**, without burning CPU in a polling loop. It is always used together with a mutex that protects the condition:

```c
pthread_mutex_lock(&q->lock);
while (q->count == 0) {                       /* WHILE, not if: spurious wakeups, and other consumers */
    pthread_cond_wait(&q->not_empty, &q->lock);   /* atomically unlocks, sleeps, and relocks */
}
item = take(q);
pthread_cond_signal(&q->not_full);            /* wake one producer waiting for space */
pthread_mutex_unlock(&q->lock);
```

`pthread_cond_signal` wakes one waiter, and `pthread_cond_broadcast` wakes all of them (use it for state changes everybody must see, such as "shutting down").

## The bounded queue (producer/consumer)

```
producers ──push──▶ [ ring buffer, capacity N ] ──pop──▶ consumers (worker threads)
               blocks when full            blocks when empty
```

It needs one mutex, plus two condition variables (`not_full` and `not_empty`) and a `closed` flag for shutdown: `pop` returns "no more items" once the queue is closed *and* empty, so the workers exit their loops and can be joined. Because it is bounded, it also gives you **backpressure**: fast producers cannot exhaust memory.

## Atomics (C11 `<stdatomic.h>`)

For simple counters and flags, atomics are lighter than a mutex:

```c
#include <stdatomic.h>

static atomic_long counter = 0;
atomic_fetch_add(&counter, 1);              /* atomic read-modify-write */
long v = atomic_load(&counter);

static atomic_bool stop = false;
atomic_store(&stop, true);
```

The default memory order (`memory_order_seq_cst`) is the easiest to reason about. Relaxed orders are an advanced topic. Atomics do not make a *group* of operations atomic: for invariants that span several variables, use a mutex.

## Avoiding shared state

The best synchronization is none:

- Give each thread its own slot in a results array (no locking), and combine the results after joining.
- Thread-local storage: `_Thread_local int x;` (C11), or `thread_local` in C23.
- Pass ownership of data through a queue instead of sharing it.

## Deadlocks

Thread A holds lock 1 and waits for lock 2; thread B holds lock 2 and waits for lock 1. Both wait forever. Prevent this by **always acquiring locks in the same global order**, never calling unknown code (callbacks) while holding a lock, and keeping the number of locks small.

## Thread safety of library functions

Some classic functions use hidden static state and are not thread-safe: `strtok` (use `strtok_r`), `strerror` (`strerror_r`), `localtime` (`localtime_r`), `rand` (`rand_r`, or a per-thread generator). stdio functions lock the `FILE` internally, so `printf` calls from different threads do not corrupt each other, but their output may interleave.

## C11 `<threads.h>`

C11 added `thrd_create`, `mtx_lock` and `cnd_wait`, a portable subset with the same concepts. pthreads remains more widespread and complete on POSIX systems.

## Debugging tips

```
# gdb                                        # lldb
(gdb) info threads                           (lldb) thread list
(gdb) thread 3                               (lldb) thread select 3
(gdb) thread apply all bt                    (lldb) bt all
(gdb) set scheduler-locking step             # only the current thread runs while stepping
(gdb) break queue.c:42 thread 2              (lldb) breakpoint set -f queue.c -l 42 -t <tid>
```

- A hung program? Attach (`gdb -p <pid>` or `lldb -p <pid>`) and run `thread apply all bt`. Look for threads blocked in `pthread_mutex_lock` or `pthread_cond_wait`.
- `valgrind --tool=helgrind ./prog` and `valgrind --tool=drd ./prog` detect races and lock-order problems. ThreadSanitizer (`-fsanitize=thread`) is faster (exercise 25).

## Common pitfalls

- Passing `&i` (the loop variable) to every thread.
- `if` instead of `while` around `pthread_cond_wait`.
- Signaling a condition without holding the lock, or changing the condition without the lock.
- Forgetting to join, or joining a detached thread.
- Returning a pointer to a thread's local variable from the thread function.
- Forgetting `-pthread`.

## Further reading

- `man 7 pthreads`, `man 3 pthread_create`, `man 3 pthread_cond_wait`
- *Programming with POSIX Threads* (David Butenhof)
- cppreference, atomics: <https://en.cppreference.com/w/c/atomic>
