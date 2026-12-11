# 03 · Exercise: `calc`, a calculator built from enums

## Dependencies

- Rust ≥ 1.88 (let chains) with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies)). `rustup update` gets the newest stable.
- `rust-gdb` for the debugging part (`sudo apt install gdb`)

## Goal

Write a calculator with variables. A line of text becomes tokens, the tokens become an expression tree, and the tree is evaluated or simplified. Each stage is an enum, and each stage is a `match`.

## Requirements

1. **Tokens**:
   - `enum Token { Num(f64), Ident(String), Op(BinOp), LParen, RParen, Equals }`, and `struct Spanned { token, pos }`, where `pos` is the token's byte offset;
   - `tokenize(&str) -> Result<Vec<Spanned>, Error>`, using `while let` over `char_indices().peekable()`.
2. **Expressions**: `enum Expr { Num(f64), Var(String), Neg(Box<Expr>), Binary { op, lhs, rhs }, Call { func, arg } }`, with the functions `sqrt`, `abs` and `ln` as an `enum Func`.
3. **Errors**:
   - `enum Error` with the variants `UnexpectedChar { pos, ch }`, `BadNumber { pos, text }`, `UnexpectedToken { pos, found }`, `UnexpectedEnd`, `UnknownVariable(String)`, `UnknownFunction { pos, name }` and `DivisionByZero`;
   - `fn pos(&self) -> Option<usize>`, written as a **single** `match` with or-patterns;
   - `Display`.
4. **Parsing**:
   - `parse(&str) -> Result<Stmt, Error>`, where `enum Stmt { Let(String, Expr), Expr(Expr) }`;
   - precedence, lowest first: `+ -`, then `* /`, then unary minus, then `^`;
   - `^` groups to the right, so `2 ^ 3 ^ 2` is 512, and `-2 ^ 2` is -4.
   - Detect `let` with a slice pattern and a let chain.
5. **`impl Display for Expr`**: prints with the fewest parentheses that keep the meaning. Parsing the output must give back the same tree.
6. **`simplify(Expr) -> Expr`**: constant folding, plus `x + 0`, `x - 0`, `0 + x`, `x * 1`, `1 * x`, `x / 1`, `x ^ 1`, `x * 0`, `x ^ 0`, `x - x` and `--x`. Write it as a `match` on `(op, lhs, rhs)` with one arm per rule. Leave `y / 0` alone, so that evaluation can report it.
7. **`struct Calculator`**: holds the variables (`pi` and `e` built in):
   - `new()`;
   - `eval(&self, &Expr) -> Result<f64, Error>`;
   - `run(&mut self, &str) -> Result<Outcome, Error>`, where `enum Outcome { Value(f64), Assigned(String, f64) }`;
   - `vars(&self)`.
8. **`calc` (the binary)**:
   - reads lines from stdin, with a `> ` prompt only when stdin is a terminal (`IsTerminal`);
   - commands: `:vars`, `:simplify EXPR`, `:tree EXPR` (`{:#?}`);
   - errors go to stderr, followed by the line and a caret under the position (past the end for `UnexpectedEnd`);
   - exit status 1 if any line failed.
9. **Tests**: unit tests for precedence, variables, every error, the display round trip and each simplification rule; integration tests that drive the binary through stdin.

## Example

```console
$ cargo run -q
> let r = 2
r = 2
> pi * r ^ 2
12.566370614359172
> :simplify x * 1 + 2 * 3
x + 6
> 2 * (3 +
error: unexpected end of input
  2 * (3 +
           ^
> cos(1)
error: unknown function 'cos'
  cos(1)
  ^
```

## How to test

```sh
cd solution
cargo test
cargo clippy --all-targets -- -D warnings
printf 'let x = 3\nx ^ 2\n:tree -x\n' | cargo run -q
```

## Questions

1. Add a `Mod` variant to `BinOp`. Which functions does the compiler make you change? What if `symbol()` had ended with `_ => '?'`?
2. Why does `Expr` need `Box` in `Neg` and `Binary`, but not in `Var`?
3. `x - x` simplifies to `0`. When is that wrong for `f64`? Is `x * 0` → `0` always right?
4. In `simplify`, the arm `(op, Num(a), Num(b)) if ...` comes first. What breaks if it comes last?

## Stretch goals

- Functions with several arguments (`max(a, b)`), stored as `Call { func, args: Vec<Expr> }`.
- `:derive x EXPR`: symbolic differentiation, one `match` arm per rule (and `simplify` to clean up the result).
- Integer and rational numbers: `enum Value { Int(i64), Ratio(i64, i64), Float(f64) }`, with overflow detection (`checked_mul`).
- Show the error caret in color (`\x1b[31m`) when stderr is a terminal.
