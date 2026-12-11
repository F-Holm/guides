# 08 · Dynamic memory

## Goals

- Know where variables live: static storage, the stack, the heap.
- Use `malloc`, `calloc`, `realloc` and `free` correctly, with clear ownership.
- Find leaks and memory errors with valgrind and AddressSanitizer.

## Where memory comes from

| Storage | Examples | Lifetime | Size |
|---------|----------|----------|------|
| static | globals, `static` locals, string literals | whole program | fixed at compile time |
| automatic (stack) | local variables, parameters | until the block ends | small (often an 8 MiB limit) |
| allocated (heap) | `malloc`, `calloc`, `realloc` | until you `free` it | as much as the system gives you |

Use the heap when the size is only known at run time, when the data must outlive the function that creates it, or when it is too big for the stack.

## The API (`<stdlib.h>`)

```c
int *v = malloc(n * sizeof *v);        /* uninitialized */
int *z = calloc(n, sizeof *z);         /* zero-initialized; checks n * size for overflow */
v = realloc(v, 2 * n * sizeof *v);     /* resize (see the warning below) */
free(v);                               /* free(NULL) is a no-op */
```

- **Always check for `NULL`.** Allocation can fail.
- Write `sizeof *ptr` instead of `sizeof(type)`: it stays correct if the type changes.
- Do not cast the result of `malloc` in C (casting is needed only in C++).
- `malloc(n * size)` can overflow. Check it, or use `calloc`, which does.

### `realloc` correctly

```c
int *tmp = realloc(v, new_cap * sizeof *v);
if (tmp == NULL) {
    /* v is still valid and still owned by you: handle the error, free it later */
    return -1;
}
v = tmp;
```

`v = realloc(v, ...)` leaks the old block when `realloc` fails. `realloc` may move the block, so every other pointer into it becomes invalid.

## A growable array (the pattern behind every "vector")

```c
struct vec {
    int *data;
    size_t len;
    size_t cap;
};

int vec_push(struct vec *v, int x) {
    if (v->len == v->cap) {
        size_t new_cap = v->cap ? v->cap * 2 : 8;   /* geometric growth: amortized O(1) */
        int *tmp = realloc(v->data, new_cap * sizeof *tmp);
        if (tmp == NULL) {
            return -1;
        }
        v->data = tmp;
        v->cap = new_cap;
    }
    v->data[v->len++] = x;
    return 0;
}

void vec_free(struct vec *v) {
    free(v->data);
    *v = (struct vec){0};
}
```

## Ownership

C does not track who must free what, so **document it** in every API:

- `char *strdup(const char *s)`: "the caller owns the result and must `free` it".
- `const char *getenv(const char *)`: "do not free; the string belongs to the environment".
- A *create/destroy* pair (`map_new` / `map_free`) owns everything inside.

Free in the reverse order of allocation, and set pointers to `NULL` after freeing when they stay in scope.

## Memory errors

| Bug | Example | Typical symptom |
|-----|---------|-----------------|
| leak | forgetting `free` | memory grows over time |
| use after free | `free(p); p->x = 1;` | random corruption, crashes later |
| double free | `free(p); free(p);` | abort: "double free detected" |
| buffer overflow | `malloc(n)`, then writing `p[n]` | heap corruption |
| uninitialized read | reading `malloc`'d memory before writing it | random values |
| freeing what was not allocated | `free(&local)` or `free(p + 1)` | abort |

The program often *seems* to work despite these bugs. Use tools to find them.

## Tools

### AddressSanitizer (GCC and Clang)

```sh
make asan     # -fsanitize=address,undefined -fno-omit-frame-pointer -g
./build/asan/prog
```

```
==1234==ERROR: AddressSanitizer: heap-use-after-free on address 0x602000000010
READ of size 4 at 0x602000000010 thread T0
    #0 0x55d3 in main src/main.c:12
...freed by thread T0 here:
    #1 0x55d3 in main src/main.c:11
```

It is fast (about 2× slower) and also detects leaks at exit (LeakSanitizer).

### Valgrind

```sh
make debug
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes ./build/debug/prog
```

Valgrind needs no recompilation. It is slower (20–50×), but it also catches uninitialized reads. Do not combine it with ASan builds.

```
==5678== 64 bytes in 1 blocks are definitely lost in loss record 1 of 1
==5678==    at 0x4846828: malloc (vg_replace_malloc.c:442)
==5678==    by 0x109189: map_put (map.c:57)
```

## `getline`: reading lines of any length (POSIX)

```c
char *line = NULL;
size_t cap = 0;
ssize_t len;
while ((len = getline(&line, &cap, stdin)) != -1) {
    /* line is null-terminated and includes the '\n'; len is its length */
}
free(line);         /* one free at the end: getline reuses and grows the buffer */
```

It needs `#define _POSIX_C_SOURCE 200809L` (before any include) when compiling with `-std=c17`.

## Flexible array members

One allocation for a header plus a variable-length payload:

```c
struct message {
    size_t len;
    char text[];                       /* must be the last member */
};
struct message *m = malloc(sizeof *m + len + 1);
```

## Debugging tips

```sh
# Stop when a heap variable changes (the watched address must be valid):
(gdb) watch -l node->count             (lldb) watchpoint set expression -- &node->count
# Run valgrind with a gdb server, and stop on the first error:
valgrind --vgdb=yes --vgdb-error=0 ./build/debug/prog   # then, in gdb: target remote | vgdb
# glibc's own checks:
MALLOC_CHECK_=3 ./prog
```

## Common pitfalls

- `sizeof ptr` instead of `sizeof *ptr` (allocates 8 bytes).
- Allocating `strlen(s)` bytes for a copy of `s`: forgetting the `+ 1` for `'\0'`.
- Losing the only pointer to a block (reassigning it, or letting it go out of scope).
- Freeing memory that another structure still points to.
- Ignoring allocation failures.
- Passing `NULL` to a library function "because the length is 0": `memcpy(dst, NULL, 0)` and `qsort(NULL, 0, ...)` are undefined behavior (UBSan reports them).

## Further reading

- `man 3 malloc`, `man 3 getline`
- AddressSanitizer: <https://github.com/google/sanitizers/wiki/AddressSanitizer>
- Valgrind quick start: <https://valgrind.org/docs/manual/quick-start.html>
