# 11 · The preprocessor

## Goals

- Understand what the preprocessor does, and inspect its output.
- Write macros that behave like functions without their classic bugs.
- Use conditional compilation for configuration and portability.
- Use X-macros and `_Generic` to remove repetition.

## A text-substitution pass

The preprocessor runs before the compiler proper. It works on *tokens*, not on C semantics: it knows nothing about types or scopes. `gcc -E file.c` shows its output. Every line starting with `#` is a *directive*.

```c
#include <stdio.h>       /* paste a header */
#define BUFFER_SIZE 4096 /* object-like macro */
#define SQUARE(x) ((x) * (x))   /* function-like macro: no space before '(' */
#undef BUFFER_SIZE
```

## Writing function-like macros safely

1. **Parenthesize every parameter, and the whole body.**

   ```c
   #define BAD_SQUARE(x) x * x
   BAD_SQUARE(1 + 2)         /* 1 + 2 * 1 + 2 == 5, not 9 */
   ```

2. **Arguments may be evaluated more than once.**

   ```c
   #define MAX(a, b) ((a) > (b) ? (a) : (b))
   MAX(i++, j)               /* i may be incremented twice */
   ```

   If it can be a function, make it a `static inline` function.

3. **Multi-statement macros go in `do { ... } while (0)`**, so they behave as a single statement after an `if`:

   ```c
   #define SWAP_INT(a, b) do { int tmp_ = (a); (a) = (b); (b) = tmp_; } while (0)

   if (x > y)
       SWAP_INT(x, y);       /* works, and the ';' is required, as after a function call */
   else
       ...
   ```

## Stringizing and token pasting

```c
#define STR(x) #x                   /* STR(hello) -> "hello" */
#define XSTR(x) STR(x)              /* expand x first: XSTR(BUFFER_SIZE) -> "4096" */
#define CONCAT(a, b) a##b           /* CONCAT(foo, 1) -> foo1 */

#define DEBUG_INT(var) printf(#var " = %d\n", var)
DEBUG_INT(count);                   /* printf("count" " = %d\n", count); */
```

Adjacent string literals are concatenated by the compiler: `"a" "b"` is `"ab"`.

## Variadic macros

```c
#define LOG(fmt, ...) fprintf(stderr, "%s:%d: " fmt "\n", __FILE__, __LINE__, __VA_ARGS__)
LOG("x = %d", x);
```

With zero extra arguments, `LOG("hi")` leaves a trailing comma in standard C17. Common workarounds: always pass at least one argument, put the format inside `__VA_ARGS__` (`#define LOG(...)`), or use C23's `__VA_OPT__(,)`, which GCC and Clang also accept as an extension.

## Predefined macros

| Macro | Value |
|-------|-------|
| `__FILE__`, `__LINE__` | current file and line |
| `__func__` | current function name (technically a variable, not a macro) |
| `__DATE__`, `__TIME__` | build date and time (they make builds non-reproducible) |
| `__STDC_VERSION__` | `201710L` for C17 |
| `__GNUC__`, `__clang__`, `_MSC_VER` | compiler detection |
| `__linux__`, `__APPLE__`, `_WIN32` | platform detection |
| `NDEBUG` | defined by you (or CMake) to disable `assert` |

## Conditional compilation

```c
#if defined(__linux__)
#  include <sys/epoll.h>
#elif defined(__APPLE__)
#  include <sys/event.h>
#else
#  error "unsupported platform"
#endif

#ifndef LOG_LEVEL
#  define LOG_LEVEL 2              /* default, overridable with -DLOG_LEVEL=0 */
#endif

#if LOG_LEVEL <= 1
    /* compiled only at verbose levels */
#endif
```

`#if` evaluates integer expressions; an undefined identifier counts as `0` (`-Wundef` warns about that). Configure builds from the outside with `-D`: `gcc -DLOG_LEVEL=0 -DWITH_COLOR ...`, `make CPPFLAGS+=-DWITH_COLOR`, or `target_compile_definitions` in CMake.

## X-macros

Keep one list and generate several things from it, so they can never get out of sync:

```c
/* colors.def: no include guard; it is included several times on purpose */
X(RED,   0xff0000)
X(GREEN, 0x00ff00)
X(BLUE,  0x0000ff)
```

```c
enum color {
#define X(name, rgb) COLOR_##name,
#include "colors.def"
#undef X
    COLOR_COUNT
};

static const char *const color_names[] = {
#define X(name, rgb) [COLOR_##name] = #name,
#include "colors.def"
#undef X
};
```

The list can also be a macro taking `X` as a parameter (`#define COLORS(X) X(RED, ...) X(GREEN, ...)`) instead of a separate file.

## `_Generic` (C11)

Type-based dispatch at compile time:

```c
#define type_name(x) _Generic((x), \
    int: "int",                    \
    double: "double",              \
    char *: "char *",              \
    const char *: "const char *",  \
    default: "other")

#define print_any(x) _Generic((x), int: print_int, double: print_double, \
                              char *: print_str, const char *: print_str)(x)
```

This is how `<tgmath.h>` makes `sqrt` work for `float`, `double` and `long double`.

## Compile-time checks

```c
static_assert(sizeof(int) == 4, "this code assumes 32-bit int");
#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))
```

## Debugging tips

- `gcc -E -P file.c | less`: see the expanded code (`-P` removes the line markers).
- `gcc -dM -E - < /dev/null`: list every predefined macro.
- Build with `-g3` (as `make debug` does) and gdb can expand macros: `macro expand SQUARE(2)`, `info macro SQUARE`. Clang's `-fdebug-macro` adds macro info for lldb, which has more limited support.

## Common pitfalls

- Missing parentheses; double evaluation; a trailing `;` inside the macro definition.
- Macros ignore scope: a macro named `min` breaks every later use of the word `min`, even in a struct member. Use UPPER_CASE names.
- A macro body that ends in a comment, or a line continuation `\` followed by trailing spaces.
- Hiding control flow (`return`, `goto`) inside macros makes code hard to read. Do it sparingly, and name such macros clearly (`CHECK_OR_RETURN`).

## Further reading

- GCC CPP manual: <https://gcc.gnu.org/onlinedocs/cpp/>
- cppreference, preprocessor: <https://en.cppreference.com/w/c/preprocessor>
