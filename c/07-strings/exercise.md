# 07 · Exercise: a configuration file parser

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))

## Goal

Parse `key = value` configuration files safely: no overflows, no `strcpy`, with clear error messages.

## Input format

```ini
# comment lines start with '#'
name    = demo server
port    = 8080          # trailing comments are allowed
greeting = "Hello, # not a comment"
path = "C:\\temp\\\"x\""
```

- Blank lines and comment lines are ignored.
- Keys match `[A-Za-z_][A-Za-z0-9_]*`.
- Unquoted values are trimmed, and end at an unquoted `#`.
- Quoted values (`"..."`) keep their spaces and `#`, and support the escapes `\"` and `\\`. Anything other than spaces or a comment after the closing quote is an error.

## Requirements

1. A string utility module (`strutil.h/.c`):
   - `char *str_trim(char *s)`: trim leading and trailing whitespace in place, and return a pointer to the first non-space character.
   - `bool str_is_identifier(const char *s)`.
   - `size_t str_copy(char *dst, size_t size, const char *src)`: bounded copy that always terminates; returns `strlen(src)` (truncation when the result is `>= size`).
2. A parser module (`config.h/.c`): `enum parse_status parse_line(const char *line, char *key, size_t key_size, char *value, size_t value_size)`, returning one of `PARSE_OK`, `PARSE_EMPTY` (blank or comment), `PARSE_NO_EQUALS`, `PARSE_BAD_KEY`, `PARSE_UNTERMINATED_QUOTE`, `PARSE_TRAILING_GARBAGE` or `PARSE_TOO_LONG`. Also `const char *parse_status_str(enum parse_status)`.
3. `parse_line` must not modify its input. Copy it into a local buffer if you need to.
4. `main.c` reads a file (path in `argv[1]`) or `stdin`, line by line with `fgets`, and prints `key=value` for each valid line. For each invalid one, it prints `<file>:<line>: <error>` to `stderr`. Lines longer than the buffer (1024 bytes) are reported as `PARSE_TOO_LONG`: consume the rest of the line, and do not treat it as a new line.
5. Exit status: 0 if every line was valid, 1 otherwise.
6. `strcpy`, `strcat`, `sprintf`, `gets` and `atoi` are forbidden. Check with `grep`.
7. A `--selftest` flag runs `assert`-based tests of `str_trim`, `str_is_identifier` and `str_copy`, including the edge cases: empty string, all spaces, exact-fit and truncating buffers.

## Example

```
$ ./build/release/kvparse tests/sample.conf
name=demo server
port=8080
greeting=Hello, # not a comment
path=C:\temp\"x"
tests/sample.conf:6: missing '='
tests/sample.conf:7: invalid key
tests/sample.conf:8: unterminated quote
tests/sample.conf:9: unexpected characters after value
$ echo $?
1
```

## Stretch goals

- Support `[section]` headers and print keys as `section.key`.
- Allow `${other_key}` interpolation in values.
- Replace `fgets` with POSIX `getline` to lift the line-length limit (after exercise 08).
