# 07 · Strings

## Goals

- Understand how C represents strings, and why the null terminator matters.
- Use `<string.h>`, `<ctype.h>` and `snprintf` correctly and safely.
- Parse text without buffer overflows.

## What a string is

C has no string type. A *string* is a sequence of `char`s **terminated by a null byte** `'\0'`. Functions find the end by scanning for that byte.

```c
char a[] = "hi";        /* array of 3 chars: 'h' 'i' '\0', modifiable */
char b[8] = "hi";       /* 8 chars; the rest are zero-filled */
const char *c = "hi";   /* pointer to a string literal: read-only, modifying it is UB */
char d[2] = "hi";       /* legal C, but NO room for '\0': d is not a string! */

sizeof a   /* 3 */      strlen(a)  /* 2: the terminator is not counted */
```

Declare pointers to literals as `const char *`. Compile with `-Wwrite-strings` so the compiler catches attempts to modify them.

## `<string.h>` essentials

| Function | What it does | Watch out for |
|----------|--------------|---------------|
| `strlen(s)` | length, excluding `'\0'` | O(n): don't call it in a loop condition |
| `strcmp(a, b)` | <0, 0 or >0 | `a == b` compares pointers, not contents |
| `strncmp(a, b, n)` | compare at most `n` chars | prefix check: `strncmp(s, "GET ", 4) == 0` |
| `strchr(s, c)` / `strrchr` | first/last occurrence of `c` | returns `NULL` if absent |
| `strstr(h, n)` | first occurrence of a substring | |
| `strspn(s, set)` / `strcspn(s, reject)` | length of the prefix made of / free of chars in a set | great for tokenizing |
| `strcpy(d, s)`, `strcat(d, s)` | copy / append | **no bounds check**: avoid them |
| `strncpy(d, s, n)` | copy at most `n` chars | does **not** null-terminate if `s` is too long; pads with zeros |
| `memcpy`, `memmove`, `memset`, `memcmp` | byte operations | `memmove` when the regions overlap |
| `strtok(s, delims)` | split in place | modifies `s`, keeps hidden state: use POSIX `strtok_r` |
| `strdup(s)` | heap copy (POSIX, C23) | you must `free` it |

## Safe copying and formatting

`snprintf` never writes more than `size` bytes, always null-terminates (when `size > 0`), and returns the length the full output *would* have had, which lets you detect truncation:

```c
char buf[16];
int n = snprintf(buf, sizeof buf, "%s:%d", host, port);
if (n < 0 || (size_t)n >= sizeof buf) {
    /* error, or truncated */
}
```

A bounded copy that reports truncation (like BSD's `strlcpy`, which is not in ISO C):

```c
size_t copy_str(char *dst, size_t size, const char *src) {
    size_t len = strlen(src);
    if (size > 0) {
        size_t n = len < size - 1 ? len : size - 1;
        memcpy(dst, src, n);
        dst[n] = '\0';
    }
    return len;          /* >= size means it was truncated */
}
```

Never pass user input as a format string: `printf(user)` is a security bug. Write `printf("%s", user)`.

## Characters: `<ctype.h>`

`isalpha`, `isdigit`, `isalnum`, `isspace`, `isupper`, `toupper`, `tolower`... Their argument must be representable as `unsigned char` (or be `EOF`). Since `char` may be signed, **cast first**:

```c
if (isspace((unsigned char)*p)) { ... }
```

## Reading lines

```c
char line[256];
while (fgets(line, sizeof line, stdin) != NULL) {
    line[strcspn(line, "\r\n")] = '\0';   /* strip the newline, if any */
    ...
}
```

If a line is longer than the buffer, `fgets` returns it in pieces. Detect this (no `'\n'` at the end before EOF), or use POSIX `getline`, which allocates as much memory as needed (exercise 08).

## Converting strings to numbers

Use `strtol`, `strtoul`, `strtoll` and `strtod`: they report errors. `atoi` does not: `atoi("abc")` and `atoi("0")` both return 0.

```c
char *end;
errno = 0;
long v = strtol(s, &end, 10);
bool ok = end != s && *end == '\0' && errno != ERANGE;
```

## Tokenizing by hand with pointers

```c
/* Split "a, b,c" on commas, trimming spaces, without modifying the input. */
const char *p = input;
while (*p) {
    p += strspn(p, " ");                 /* skip leading spaces */
    size_t len = strcspn(p, ",");        /* field length */
    printf("[%.*s]\n", (int)len, p);     /* print exactly len chars */
    p += len;
    if (*p == ',') p++;
}
```

`%.*s` prints a substring without copying it and without needing a terminator.

## Encoding

`char` is one byte. UTF-8 text stores non-ASCII characters in 2 to 4 bytes, so `strlen("ñ")` is 2, and `toupper` only works on ASCII. Treat text as bytes unless you use a Unicode library.

## Debugging tips

- gdb: `print s` shows the string; `print *s@20` shows 20 chars; `x/s s` shows memory as a string.
- lldb: `print s`; `memory read -f s s`.
- A string that prints with garbage at the end almost always means a missing `'\0'`.

## Common pitfalls

- Forgetting space for `'\0'`: `char buf[strlen(s)]` is one byte short.
- `sizeof` vs `strlen`: `sizeof ptr` is the pointer size.
- Comparing with `==`.
- `strncpy` leaving the destination unterminated.
- Modifying a string literal.
- Returning a pointer to a local `char buf[]`.

## Further reading

- `man 3 string`, `man 3 snprintf`, `man 3 strtol`, `man 3 strtok_r`
- SEI CERT C, rules STR30 to STR38 (strings)
