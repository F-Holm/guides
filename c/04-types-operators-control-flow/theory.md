# 04 · Types, operators and control flow

## Goals

- Know C's built-in types, their sizes and ranges, and when to use fixed-width types.
- Understand integer promotions, conversions and the operators that trip people up.
- Recognize undefined behavior (UB) and avoid it.
- Write the control-flow constructs idiomatically.

## Basic types

| Type | Guaranteed minimum | Typical on 64-bit Linux |
|------|--------------------|-------------------------|
| `char` | 8 bits (signedness is implementation-defined!) | 8 bits, signed on x86, unsigned on ARM |
| `short` | 16 bits | 16 |
| `int` | 16 bits | 32 |
| `long` | 32 bits | 64 (but 32 on 64-bit Windows) |
| `long long` | 64 bits | 64 |
| `float` / `double` | | IEEE-754 32 / 64 bits |
| `_Bool` / `bool` | | `<stdbool.h>` gives `bool`, `true`, `false` |

Every integer type except `char`, which stands alone, comes as `signed` (the default) and `unsigned`.

```c
#include <limits.h>
#include <stdio.h>

int main(void) {
    printf("int: %zu bytes, %d .. %d\n", sizeof(int), INT_MIN, INT_MAX);
    printf("long: %zu bytes\n", sizeof(long));
    printf("char is %s\n", CHAR_MIN < 0 ? "signed" : "unsigned");
}
```

`sizeof` gives the size in bytes as a `size_t` (an unsigned type for sizes and indexes; print it with `%zu`).

## Fixed-width types: `<stdint.h>` and `<inttypes.h>`

When the exact size matters (file formats, network protocols, bit manipulation, hashing), use:

```c
#include <inttypes.h>   /* includes <stdint.h> and adds printf macros */
#include <stdint.h>

uint8_t  byte  = 0xFF;
int32_t  delta = -5;
uint64_t big   = UINT64_C(1) << 40;
printf("%" PRIu64 " %" PRId32 " %" PRIx8 "\n", big, delta, byte);
```

There are also `intptr_t`/`uintptr_t` (an integer that can hold a pointer), `ptrdiff_t` (the difference between two pointers), `SIZE_MAX`, and `INT32_MAX`.

## Literals

```c
42      /* int */           42u   /* unsigned */     42L  /* long */     42ull /* unsigned long long */
0x2A    /* hex */           052   /* octal! leading 0 */
3.14    /* double */        3.14f /* float */        1e-3 /* double */
'A'     /* int (yes: int)*/ "A"   /* char[2] */
```

## Integer promotions and the usual arithmetic conversions

Before arithmetic, types smaller than `int` are **promoted to `int`**. When the two operands then have different types, they are converted to a *common type*. If one of them is unsigned with a rank at least as high as the other's, **the signed one becomes unsigned**.

```c
unsigned int u = 1;
int i = -1;
if (i < u) {
    puts("expected");
} else {
    puts("surprise!");   /* printed: -1 is converted to UINT_MAX */
}

size_t len = 3;
for (int k = 0; k < len - 4; k++) { }   /* len - 4 wraps around to a huge number */
```

`-Wextra` (it enables `-Wsign-compare`) warns about the first case. Use `-Wconversion` to get warnings about implicit narrowing as well.

## Operators worth knowing well

```c
7 / 2      /* 3: integer division truncates toward zero */
-7 / 2     /* -3 */
-7 % 2     /* -1: the sign follows the dividend */
7.0 / 2    /* 3.5 */

x & y   x | y   x ^ y   ~x   x << n   x >> n     /* bitwise */
a && b  a || b  !a                              /* logical, short-circuit */

flags |= FLAG_A;        /* set a bit */
flags &= ~FLAG_A;       /* clear a bit */
flags ^= FLAG_A;        /* toggle a bit */
if (flags & FLAG_A)     /* test a bit */
```

- `i++` vs `++i`: the value of the expression differs, the side effect is the same.
- The comma operator `a, b` evaluates `a`, then yields `b`.
- `cond ? a : b`: the conditional (ternary) operator.
- Precedence trap: `x & 1 == 0` parses as `x & (1 == 0)`. Use parentheses with bitwise operators.

## Undefined behavior

The standard simply does not define what some operations do. The compiler is allowed to assume they never happen, and optimizes accordingly. Common sources:

| Undefined | Safe alternative |
|-----------|------------------|
| signed overflow: `INT_MAX + 1` | check first, use `__builtin_add_overflow`, or use unsigned types (they wrap around modulo 2ⁿ, which is well defined) |
| shifting by ≥ width or by a negative amount: `1 << 32` | check `n < 32` |
| left-shifting into the sign bit: `1 << 31` on a 32-bit `int` | `1u << 31` |
| division by zero, `INT_MIN / -1` | check |
| reading an uninitialized variable | initialize |
| modifying a variable twice without sequencing: `i = i++` | split into statements |

```c
/* Overflow-safe addition */
#include <limits.h>
#include <stdbool.h>

bool add_checked(int a, int b, int *out) {
    if ((b > 0 && a > INT_MAX - b) || (b < 0 && a < INT_MIN - b)) {
        return false;
    }
    *out = a + b;
    return true;
}
```

GCC and Clang also offer `__builtin_add_overflow(a, b, &out)`, `__builtin_mul_overflow` and `__builtin_sub_overflow` (C23 standardizes them as `ckd_add`, `ckd_mul` and `ckd_sub` in `<stdckdint.h>`). Compile with `-fsanitize=undefined` to catch UB at run time.

## Control flow

```c
if (x > 0) { ... } else if (x < 0) { ... } else { ... }

switch (op) {
case '+':
    r = a + b;
    break;
case '-':
    r = a - b;
    break;
default:            /* always handle the unexpected */
    return -1;
}                   /* forgetting break = fall-through; -Wimplicit-fallthrough warns */

for (size_t i = 0; i < n; i++) { ... }
while (cond) { ... }
do { ... } while (cond);       /* runs at least once */

continue;   /* next iteration */
break;      /* leave the loop or switch */
goto cleanup; /* acceptable for error cleanup (exercise 14), not for loops */
```

Loop over an unsigned counter in reverse without wrapping below zero:

```c
for (size_t i = n; i-- > 0; ) { use(v[i]); }
```

## Floating point

- `0.1 + 0.2 != 0.3`. Compare with a tolerance: `fabs(a - b) < 1e-9`.
- Dividing by zero gives `inf` or `nan`, not a crash. Check with `isinf()` and `isnan()` from `<math.h>`.
- Link `-lm` when you use `<math.h>` functions (needed on Linux).

## Common pitfalls

- Assuming `char` is signed, or that `long` is 64 bits.
- Mixing signed and unsigned values in comparisons.
- `if (x = 0)` instead of `if (x == 0)`: `-Wall` warns about it.
- Printing with the wrong format specifier: `%d` for a `size_t` or a `long`. Use `%zu`, `%ld`, and the `PRI*` macros.
- `abs(INT_MIN)` is UB.

## Further reading

- cppreference, arithmetic types: <https://en.cppreference.com/w/c/language/arithmetic_types>
- cppreference, implicit conversions: <https://en.cppreference.com/w/c/language/conversion>
- John Regehr, *A Guide to Undefined Behavior in C and C++*
