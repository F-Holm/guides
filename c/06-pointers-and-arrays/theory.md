# 06 · Pointers and arrays

## Goals

- Understand what a pointer is, and use `&`, `*`, `NULL` and pointer arithmetic.
- Know exactly how arrays and pointers relate (and where they differ).
- Write const-correct interfaces.
- Write generic code with `void *` and function pointers, like `qsort`.

## Pointers

A pointer holds a memory address. Its type says what lives at that address.

```c
int x = 42;
int *p = &x;        /* p holds the address of x */
printf("%d\n", *p); /* 42: dereference = read what p points to */
*p = 7;             /* x is now 7 */
printf("%p\n", (void *)p);

int *q = NULL;      /* points nowhere; dereferencing it is UB (usually a crash) */
if (q != NULL) { ... }
```

Declaration syntax reads from the name outwards: `int *p` means "`*p` is an `int`". In `int *a, b;` only `a` is a pointer.

## Pointer arithmetic

Adding `n` to a pointer moves it by `n` **elements**, not bytes:

```c
int v[4] = {10, 20, 30, 40};
int *p = v;          /* &v[0] */
p + 1                /* &v[1]: the address grows by sizeof(int) */
*(p + 2)             /* 30, exactly the same as p[2] */
int *end = v + 4;    /* one past the end: valid to compute and compare, NOT to dereference */
end - p              /* 4: the difference has type ptrdiff_t */

for (int *it = v; it != end; it++) {
    printf("%d\n", *it);
}
```

`a[i]` is *defined* as `*(a + i)`. Pointer arithmetic is only valid within one array (plus one past its end).

## Arrays and decay

An array is a block of contiguous elements, not a pointer. In most expressions, though, an array's name **decays** into a pointer to its first element:

```c
int v[4];
sizeof v              /* 16: the whole array */
int *p = v;           /* decay: p == &v[0] */
sizeof p              /* 8: just a pointer */

void f(int a[]);      /* exactly the same as void f(int *a): the size is lost */
```

So functions that take arrays also need the length:

```c
size_t count = sizeof v / sizeof v[0];     /* only works where v is a real array */
long sum(const int *v, size_t n);
```

A common macro: `#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))`. It silently returns the wrong value if `a` is a pointer, so use it only on real arrays.

### Multidimensional arrays

```c
int m[2][3] = {{1, 2, 3}, {4, 5, 6}};   /* 2 rows of 3 ints, stored row by row */
m[1][2]                                  /* 6 */

/* As a flat buffer (common for dynamically sized matrices): */
int *flat = &m[0][0];
flat[1 * 3 + 2]                          /* 6: row * cols + col */
```

## `const` and pointers

```c
const int *p;        /* pointer to const int: you can't modify *p, you can change p */
int *const p;        /* const pointer to int: you can modify *p, you can't change p */
const int *const p;  /* neither */
```

Use `const` on pointer parameters the function does not modify. It documents the contract and the compiler enforces it:

```c
size_t my_strlen(const char *s);
void fill(int *dst, size_t n, int value);
```

## Pointers to pointers

```c
char *words[] = {"pear", "apple"};   /* an array of pointers */
char **w = words;                    /* w[1] is a char *, w[1][0] is 'a' */

int main(int argc, char **argv)      /* same as char *argv[] */

void make_null(int **pp) { *pp = NULL; }   /* to modify the caller's pointer */
```

## `void *`: a pointer to anything

`void *` can hold any object pointer, and converts to and from other object pointer types without a cast. You cannot dereference it or do arithmetic on it: convert it to `unsigned char *` to work byte by byte.

```c
void swap_bytes(void *a, void *b, size_t size) {
    unsigned char *pa = a, *pb = b;
    for (size_t i = 0; i < size; i++) {
        unsigned char t = pa[i];
        pa[i] = pb[i];
        pb[i] = t;
    }
}
```

## Function pointers

```c
int add(int a, int b) { return a + b; }
int sub(int a, int b) { return a - b; }

int (*op)(int, int) = add;    /* op is a pointer to a function (int, int) -> int */
op(2, 3);                     /* 5 */

typedef int (*binop)(int, int);           /* a typedef makes them readable */
binop table[] = {add, sub};               /* a dispatch table */
table[1](5, 3);                           /* 2 */
```

The standard library uses them for generic algorithms:

```c
#include <stdlib.h>

static int cmp_int(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);   /* not x - y, which can overflow */
}

int v[] = {3, 1, 2};
qsort(v, 3, sizeof v[0], cmp_int);
int key = 2;
int *found = bsearch(&key, v, 3, sizeof v[0], cmp_int);
```

To sort an array of strings (`char *words[]`), each element is a `char *`, so the comparator receives `char **` disguised as `const void *`:

```c
static int cmp_str(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}
```

## Debugging tips

```sh
# gdb                                   # lldb
(gdb) print p                           (lldb) print p
(gdb) print *p                          (lldb) print *p
(gdb) print *v@4      # 4 elements      (lldb) parray 4 v
(gdb) print/x x       # in hex          (lldb) print/x x
(gdb) x/4dw v         # raw memory      (lldb) memory read -s4 -fd -c4 v
```

## Common pitfalls

- **Dangling pointers**: pointing to a local variable that has gone out of scope, or to freed memory.
- **Off-by-one**: `v[n]` is past the end. `p <= end` instead of `p < end`.
- **`sizeof` on a decayed array** inside a function gives the pointer size.
- **Comparator overflow**: `return x - y;` overflows for large values.
- **Wrong level of indirection in comparators** for arrays of pointers.
- **Uninitialized pointers** hold garbage addresses. Initialize them to `NULL`.

## Further reading

- cppreference, pointer declaration: <https://en.cppreference.com/w/c/language/pointer>
- `man 3 qsort`, `man 3 bsearch`
- The "clockwise/spiral rule" for reading declarations; `cdecl` (`sudo apt install cdecl`): `cdecl explain 'int (*f)(int)'`
