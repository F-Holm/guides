# 09 · Exercise: a dynamic value type

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))
- Optional: `pahole` (`sudo apt install dwarves`) to inspect struct layouts

## Goal

Implement a small JSON-like value type with a tagged union: the core data structure of interpreters, serializers and configuration systems.

## Requirements

1. In `value.h`, define:

   ```c
   enum value_kind { VALUE_NULL, VALUE_BOOL, VALUE_NUMBER, VALUE_STRING, VALUE_LIST };
   ```

   and an **opaque** `struct value`. In `value.c`, it is a tagged union: a `kind` plus an anonymous union of `bool`, `double`, an owned `char *`, and a list (`struct value **items; size_t len, cap;`).
2. Constructors that allocate: `value_null()`, `value_bool(bool)`, `value_number(double)`, `value_string(const char *)` (copies the string) and `value_list()`. Each returns `NULL` on allocation failure.
3. `int value_list_push(struct value *list, struct value *item)`: the list **takes ownership** of `item`. Returns -1 on failure, or if `list` is not a list (in which case the caller keeps ownership).
4. Accessors: `enum value_kind value_kind(const struct value *)`, `size_t value_len(const struct value *)` (0 for non-lists) and `const struct value *value_at(const struct value *, size_t)`.
5. `void value_print(const struct value *v, FILE *out)`: prints JSON (strings quoted, with `"` and `\` escaped; numbers with `%g`; lists as `[a, b]`).
6. `void value_free(struct value *v)`: frees recursively. Accepts `NULL`.
7. `bool value_equal(const struct value *a, const struct value *b)`: deep equality.
8. Every `switch` on `value_kind` lists all the cases and has **no** `default:`, so that `-Wswitch` catches a missing case when a new kind is added.
9. `main.c`:
   - `values demo`: builds `[1, "two", [true, null], "quote \" and backslash \\", 3.5]`, prints it, deep-copies it with a `value_clone` you also write, checks `value_equal`, and frees both.
   - `values layout`: prints `sizeof` and `offsetof` for every member of two structs with the same members in different orders (one badly ordered, one well ordered), and uses `static_assert` to document the size of the well-ordered one on 64-bit platforms (guarded with `#if UINTPTR_MAX == 0xFFFFFFFFFFFFFFFF`).
10. Clean under ASan and valgrind.

## Example

```
$ ./build/release/values demo
[1, "two", [true, null], "quote \" and backslash \\", 3.5]
clone equal: yes
$ ./build/release/values layout
struct padded:  size 24
  c   offset 0
  d   offset 8
  s   offset 16
  e   offset 18
struct packed:  size 16
  d   offset 0
  s   offset 8
  c   offset 10
  e   offset 11
```

## Stretch goals

- Add `VALUE_OBJECT` (a key–value list) and fix every `switch` the compiler now warns about.
- Run `pahole build/debug/main.o` (or `ptype /o` in gdb) and compare its output with yours.
- Write a parser for the printed format (after exercise 07, it is a recursive descent parser like exercise 05's).
