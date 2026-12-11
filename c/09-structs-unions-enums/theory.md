# 09 · Structs, unions and enums

## Goals

- Define and use structs, enums and unions idiomatically.
- Understand memory layout: alignment, padding, `offsetof`.
- Model "one of several kinds" safely with tagged unions.
- Hide implementation details with opaque types.

## Structs

```c
struct point {
    double x;
    double y;
};

struct point a = {1.0, 2.0};                 /* positional */
struct point b = {.y = 5.0};                 /* designated: x is zero-initialized */
struct point c = a;                          /* copies every member */
a.x = 3.0;

struct point *p = &a;
p->x = 4.0;                                  /* same as (*p).x */

/* Compound literal: an unnamed struct value */
draw((struct point){.x = 1, .y = 2});
```

- Structs are copied by value (assignment, parameters, return values). Pass large structs by pointer (`const struct big *`) to avoid copying.
- `==` does not work on structs. Compare member by member (`memcmp` is wrong when there is padding).
- `typedef struct point point;` is a matter of style. Many codebases, including the Linux kernel, prefer writing `struct point` everywhere.

## Layout, alignment and padding

Each type has an *alignment*: its address must be a multiple of it (`_Alignof(double)` is usually 8). The compiler inserts **padding** between members, and at the end, so that every member is aligned and arrays of the struct stay aligned.

```c
#include <stddef.h>   /* offsetof */

struct bad {          /* offsets on x86-64 */
    char  c;          /* 0, then 7 bytes of padding */
    double d;         /* 8 */
    char  e;          /* 16, then 7 bytes of padding */
};                    /* sizeof == 24 */

struct good {
    double d;         /* 0 */
    char  c;          /* 8 */
    char  e;          /* 9, then 6 bytes of padding */
};                    /* sizeof == 16 */

printf("%zu\n", offsetof(struct bad, d));   /* 8 */
```

Order members from largest to smallest alignment to minimize padding. Tools: `pahole` (from the `dwarves` package) shows holes, and `-Wpadded` warns about them.

Check assumptions at compile time:

```c
#include <assert.h>
static_assert(sizeof(struct good) == 16, "unexpected padding");
```

Never `fwrite` a struct to a file or a socket and expect another machine or compiler to read it back: padding, endianness and type sizes differ. Serialize field by field (exercises 10 and 17).

## Bit-fields

```c
struct perms {
    unsigned read  : 1;
    unsigned write : 1;
    unsigned exec  : 1;
};
```

They are compact, but their layout is implementation-defined. Use them for in-memory flags, never for file or wire formats. Plain `unsigned` masks (`flags & PERM_READ`) are often clearer.

## Enums

```c
enum color { RED, GREEN, BLUE };              /* 0, 1, 2 */
enum http_status { OK = 200, NOT_FOUND = 404 };

enum color c = GREEN;
switch (c) {                                  /* -Wswitch warns about missing cases */
case RED:   ...; break;
case GREEN: ...; break;
case BLUE:  ...; break;
}
```

Enum constants are `int`s. The compiler does not stop you from storing other values in an enum variable, so validate input. A trailing `COLOR_COUNT` member is a common trick for sizing tables.

## Unions

All members of a union share the same storage, and its size is that of the largest member. Only the member written last holds a meaningful value.

```c
union number {
    int64_t i;
    double d;
};
```

### Tagged unions

Pair a union with an enum that says which member is active:

```c
enum shape_kind { SHAPE_CIRCLE, SHAPE_RECT };

struct shape {
    enum shape_kind kind;
    union {                       /* anonymous union (C11): access s.radius directly */
        double radius;
        struct { double w, h; };
    };
};

double area(const struct shape *s) {
    switch (s->kind) {
    case SHAPE_CIRCLE: return 3.14159265 * s->radius * s->radius;
    case SHAPE_RECT:   return s->w * s->h;
    }
    return 0.0;
}
```

This is how interpreters represent dynamically typed values, how parsers represent syntax trees, and how protocols represent messages.

## Opaque types

Declare the struct in the header *without* its members, and define it only in the `.c` file:

```c
/* stack.h */
struct stack;                                /* incomplete type */
struct stack *stack_new(void);
void stack_push(struct stack *s, int v);
void stack_free(struct stack *s);
```

Users can only hold pointers to it and must go through the API. You can then change the representation without breaking or recompiling them. `FILE` works this way. So does `strmap` in exercise 08.

## Self-referential structs

```c
struct node {
    int value;
    struct node *next;            /* a pointer to its own type is fine; a member of it is not */
};
```

## Debugging tips

```
(gdb) print *shape                  (lldb) print *shape
(gdb) ptype struct shape            (lldb) type lookup shape
(gdb) ptype /o struct bad           # shows offsets and padding holes!
(gdb) print sizeof(struct bad)      (lldb) print sizeof(struct bad)
(gdb) set print pretty on
```

## Common pitfalls

- Reading a different union member than the one written last. Type punning through unions is allowed in C, but it is easy to misuse. Prefer `memcpy` for reinterpreting bytes.
- Forgetting to update the tag when changing the active member.
- Comparing structs with `memcmp`: the padding bytes contain garbage.
- Assuming a struct's layout or size across compilers or platforms.
- A `switch` on an enum with a `default:` hides the "missing case" warning when you add a new enumerator.

## Further reading

- cppreference, struct declaration: <https://en.cppreference.com/w/c/language/struct>
- *The Lost Art of Structure Packing*, Eric S. Raymond: <http://www.catb.org/esr/structure-packing/>
