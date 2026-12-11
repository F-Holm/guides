# 05 · Functions and multi-file programs

## Goals

- Declare, define and call functions correctly, and understand pass-by-value.
- Split a program into modules with headers: interface vs implementation.
- Control visibility with `static` and `extern` (linkage).
- Use recursion where it fits.

## Declarations vs definitions

```c
int square(int x);              /* declaration (prototype): name, parameters, return type */

int square(int x) {             /* definition: the body; exactly one in the whole program */
    return x * x;
}
```

A function must be *declared* before it is called. Headers exist to share declarations between `.c` files.

- `int f(void)` takes no arguments. `int f()` in C17 means "unspecified arguments" and disables checking (C23 changes this). Always write `void`.
- A function that does not return a value has return type `void`.

## Pass-by-value

C always copies arguments. To let a function modify the caller's variable, pass its address:

```c
void swap(int *a, int *b) {
    int tmp = *a;
    *a = *b;
    *b = tmp;
}

int x = 1, y = 2;
swap(&x, &y);       /* x == 2, y == 1 */
```

Arrays are the exception that is not really an exception: an array argument *decays* into a pointer to its first element (exercise 06), so the function receives a pointer, not a copy.

Functions return one value. To return more, use output parameters (`bool parse(const char *s, int *out)`) or return a `struct`.

## Headers

A header holds the **interface** of a module: types, constants, prototypes. The `.c` file holds the **implementation**.

```c
/* counter.h */
#ifndef COUNTER_H            /* include guard: safe to #include twice */
#define COUNTER_H

void counter_increment(void);
int counter_value(void);

#endif
```

```c
/* counter.c */
#include "counter.h"         /* include your own header first: it checks the header is self-contained */

static int value;            /* private to this file */

void counter_increment(void) { value++; }
int counter_value(void) { return value; }
```

Rules of thumb:

- `#include "local.h"` searches the current directory first; `#include <system.h>` searches only the system and `-I` paths.
- Never define (non-`static inline`) functions or variables in a header: two `.c` files including it would produce two definitions ("multiple definition" link error).
- Each header includes what *it* needs, and nothing more.
- Prefix public names with the module name (`counter_`), because C has a single global namespace.
- `#pragma once` is a widely supported, non-standard alternative to include guards.

## Linkage: `static` and `extern`

| Where | Keyword | Meaning |
|-------|---------|---------|
| file scope, function or variable | (none) | **external linkage**: visible from other files |
| file scope, function or variable | `static` | **internal linkage**: private to this translation unit |
| inside a function, variable | `static` | keeps its value between calls (static storage duration) |
| a declaration | `extern` | "defined somewhere else" |

Sharing a global variable (sparingly!):

```c
/* config.h */
extern int verbose;          /* declaration: no storage */

/* config.c */
int verbose = 0;             /* the one definition */

/* any other .c */
#include "config.h"
if (verbose) { ... }
```

A static local variable:

```c
int next_id(void) {
    static int id = 0;       /* initialized once, before the program starts */
    return ++id;
}
```

Make every function `static` unless another file needs it. This keeps the global namespace clean and lets the compiler inline or remove the function. `-Wmissing-prototypes` warns about non-static functions that have no prototype in scope, which usually means one you forgot to make `static`.

## Recursion

A function can call itself. Each call gets its own stack frame with its own local variables.

```c
unsigned long long factorial(unsigned n) {
    return n <= 1 ? 1 : n * factorial(n - 1);
}
```

Recursion fits recursive structures naturally: trees, grammars, divide and conquer. Remember the stack is limited (often 8 MiB): very deep recursion crashes with a stack overflow. Functions that call each other recursively (*mutual recursion*) need a forward declaration:

```c
static bool is_odd(unsigned n);
static bool is_even(unsigned n) { return n == 0 ? true : is_odd(n - 1); }
static bool is_odd(unsigned n)  { return n == 0 ? false : is_even(n - 1); }
```

## `inline`

`static inline` functions in headers are the common way to share tiny helpers without a link-time cost:

```c
/* util.h */
static inline int max_int(int a, int b) { return a > b ? a : b; }
```

## Function pointers (preview)

Functions have addresses too: `int (*op)(int, int) = add; op(2, 3);`. Exercise 06 covers them.

## Common pitfalls

- **Missing prototype**: calling a function before declaring it. C17 compilers warn with `-Wimplicit-function-declaration`; treat it as an error.
- **Definitions in headers** → `multiple definition of 'x'` at link time.
- **Returning a pointer to a local variable**: the local is gone when the function returns.
- **Forgetting `static`** on helpers → name clashes between modules, like two `static`-less `parse()` functions.
- **Circular includes**: break them with forward declarations (`struct node;`).

## Further reading

- cppreference, storage duration and linkage: <https://en.cppreference.com/w/c/language/storage_duration>
- *The C Programming Language* (K&R), chapter 4
