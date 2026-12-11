# 05 · Exercise: a modular expression calculator

## Dependencies

- `make` or `cmake`, and `gcc` or `clang` (see the [C README](../README.md#install))

## Goal

Build an integer calculator split into modules, using a **recursive descent parser**: one function per grammar rule, calling each other recursively.

```
expr   := term   (('+' | '-') term)*
term   := factor (('*' | '/' | '%') factor)*
factor := NUMBER | '(' expr ')' | '-' factor
```

## Requirements

1. Modules (each with its own header and include guard):
   - `lexer.h/.c`: turns a string into tokens. Public API: `void lexer_init(const char *src)`, `struct token lexer_next(void)` and `struct token lexer_peek(void)`. The current position is a **`static`** variable inside `lexer.c`.
   - `parser.h/.c`: `bool parse_expression(const char *src, long *result, const char **error)`. The rule functions `expr`, `term` and `factor` are `static` and mutually recursive.
   - `config.h/.c`: `extern bool calc_verbose;`, defined in `config.c`. When it is set, the lexer prints every token it produces to `stderr`.
   - `main.c`: reads lines from `stdin` (`fgets`) and prints the result or `error: <message>` for each one. `-v` as the first argument sets `calc_verbose`.
2. Errors to detect: unexpected token, missing `)`, trailing input, division or modulo by zero, and numbers that do not fit in a `long`.
3. Count how many expressions were evaluated with a **`static` local variable** in a function `int next_expression_id(void)`, and prefix each output with it: `[1] 7`.
4. Only the public API functions have external linkage. Check this with `nm build/release/*.o`: every other function must show as `t` (local) or not appear at all.
5. Builds with no warnings with `-Wall -Wextra -Wpedantic -Wmissing-prototypes`.

## Example

```
$ printf '1 + 2 * 3\n(1 + 2) * 3\n-(4 - 10) %% 4\n2 * (3\n7 / 0\n' | ./build/release/calc
[1] 7
[2] 9
[3] 2
[4] error: expected ')'
[5] error: division by zero
$ echo '2*3' | ./build/release/calc -v
token NUMBER 2
token '*'
token NUMBER 3
token END
[1] 6
```

## Stretch goals

- Add `^` (power, right-associative, binding tighter than `*`). Where in the grammar does it go?
- Detect overflow in `+`, `-` and `*` (reuse your checked arithmetic from exercise 04).
- Add variables: `x = 3` then `x * 2`.
