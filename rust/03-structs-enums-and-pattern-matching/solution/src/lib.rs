//! A small calculator: tokens, an expression tree, evaluation and
//! simplification, all built from structs and enums and taken apart with
//! pattern matching.
//!
//! ```
//! let mut calc = calc::Calculator::new();
//! assert_eq!(calc.run("let r = 2"), Ok(calc::Outcome::Assigned("r".into(), 2.0)));
//! assert_eq!(calc.run("3 * r ^ 2"), Ok(calc::Outcome::Value(12.0)));
//! ```

use std::collections::HashMap;
use std::fmt;

// ---------------------------------------------------------------- tokens ---

/// A token: an enum whose variants carry different data.
#[derive(Debug, Clone, PartialEq)]
pub enum Token {
    Num(f64),
    Ident(String),
    Op(BinOp),
    LParen,
    RParen,
    Equals,
}

/// A token and the byte offset where it starts, for error messages.
#[derive(Debug, Clone, PartialEq)]
pub struct Spanned {
    pub token: Token,
    pub pos: usize,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum BinOp {
    Add,
    Sub,
    Mul,
    Div,
    Pow,
}

impl BinOp {
    fn from_char(c: char) -> Option<BinOp> {
        match c {
            '+' => Some(BinOp::Add),
            '-' => Some(BinOp::Sub),
            '*' => Some(BinOp::Mul),
            '/' => Some(BinOp::Div),
            '^' => Some(BinOp::Pow),
            _ => None,
        }
    }

    fn symbol(self) -> char {
        match self {
            BinOp::Add => '+',
            BinOp::Sub => '-',
            BinOp::Mul => '*',
            BinOp::Div => '/',
            BinOp::Pow => '^',
        }
    }

    /// Binding power: higher binds tighter.
    fn precedence(self) -> u8 {
        match self {
            BinOp::Add | BinOp::Sub => 1,
            BinOp::Mul | BinOp::Div => 2,
            BinOp::Pow => 4, // above unary minus (3): -2^2 is -(2^2)
        }
    }
}

pub fn tokenize(input: &str) -> Result<Vec<Spanned>, Error> {
    let mut tokens = Vec::new();
    let mut chars = input.char_indices().peekable();
    while let Some(&(pos, c)) = chars.peek() {
        let token = match c {
            ' ' | '\t' => {
                chars.next();
                continue;
            }
            '0'..='9' | '.' => {
                let mut end = pos;
                while let Some(&(i, d)) = chars.peek() {
                    if !(d.is_ascii_digit() || d == '.') {
                        break;
                    }
                    end = i + d.len_utf8();
                    chars.next();
                }
                let text = &input[pos..end];
                let value = text.parse().map_err(|_| Error::BadNumber {
                    pos,
                    text: text.into(),
                })?;
                Token::Num(value)
            }
            c if c.is_alphabetic() || c == '_' => {
                let mut name = String::new();
                while let Some(&(_, d)) = chars.peek() {
                    if !(d.is_alphanumeric() || d == '_') {
                        break;
                    }
                    name.push(d);
                    chars.next();
                }
                Token::Ident(name)
            }
            _ => {
                chars.next();
                match c {
                    '(' => Token::LParen,
                    ')' => Token::RParen,
                    '=' => Token::Equals,
                    _ => match BinOp::from_char(c) {
                        Some(op) => Token::Op(op),
                        None => return Err(Error::UnexpectedChar { pos, ch: c }),
                    },
                }
            }
        };
        tokens.push(Spanned { token, pos });
    }
    Ok(tokens)
}

// ------------------------------------------------------------ expressions ---

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Func {
    Sqrt,
    Abs,
    Ln,
}

impl Func {
    fn from_name(name: &str) -> Option<Func> {
        match name {
            "sqrt" => Some(Func::Sqrt),
            "abs" => Some(Func::Abs),
            "ln" => Some(Func::Ln),
            _ => None,
        }
    }

    fn name(self) -> &'static str {
        match self {
            Func::Sqrt => "sqrt",
            Func::Abs => "abs",
            Func::Ln => "ln",
        }
    }
}

/// An expression tree. A recursive enum needs indirection: an `Expr` cannot
/// contain an `Expr` directly (its size would be infinite), but it can hold a
/// `Box<Expr>`, a pointer to one on the heap.
#[derive(Debug, Clone, PartialEq)]
pub enum Expr {
    Num(f64),
    Var(String),
    Neg(Box<Expr>),
    Binary {
        op: BinOp,
        lhs: Box<Expr>,
        rhs: Box<Expr>,
    },
    Call {
        func: Func,
        arg: Box<Expr>,
    },
}

impl Expr {
    pub fn binary(op: BinOp, lhs: Expr, rhs: Expr) -> Expr {
        Expr::Binary {
            op,
            lhs: Box::new(lhs),
            rhs: Box::new(rhs),
        }
    }

    fn precedence(&self) -> u8 {
        match self {
            Expr::Binary { op, .. } => op.precedence(),
            Expr::Neg(_) => 3,
            Expr::Num(n) if *n < 0.0 => 3, // prints like a negation
            Expr::Num(_) | Expr::Var(_) | Expr::Call { .. } => 5,
        }
    }
}

/// Prints with the fewest parentheses that keep the meaning.
impl fmt::Display for Expr {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Expr::Num(n) => write!(f, "{n}"),
            Expr::Var(name) => write!(f, "{name}"),
            Expr::Neg(inner) => {
                if inner.precedence() < 3 {
                    write!(f, "-({inner})")
                } else {
                    write!(f, "-{inner}")
                }
            }
            Expr::Call { func, arg } => write!(f, "{}({arg})", func.name()),
            Expr::Binary { op, lhs, rhs } => {
                let p = op.precedence();
                // ^ groups to the right, the others to the left: a-(b-c) and (a^b)^c
                // need their parentheses, (a-b)-c and a^(b^c) do not.
                let right_assoc = *op == BinOp::Pow;
                let left_parens = lhs.precedence() < p || (right_assoc && lhs.precedence() == p);
                let right_parens = rhs.precedence() < p || (!right_assoc && rhs.precedence() == p);
                let wrap = |e: &Expr, parens: bool| {
                    if parens {
                        format!("({e})")
                    } else {
                        e.to_string()
                    }
                };
                write!(
                    f,
                    "{} {} {}",
                    wrap(lhs, left_parens),
                    op.symbol(),
                    wrap(rhs, right_parens)
                )
            }
        }
    }
}

// ----------------------------------------------------------------- errors ---

/// Everything that can go wrong. Variants with a position let the caller
/// point at the problem.
#[derive(Debug, Clone, PartialEq)]
pub enum Error {
    UnexpectedChar { pos: usize, ch: char },
    BadNumber { pos: usize, text: String },
    UnexpectedToken { pos: usize, found: String },
    UnexpectedEnd,
    UnknownVariable(String),
    UnknownFunction { pos: usize, name: String },
    DivisionByZero,
}

impl Error {
    /// The byte offset to point at, if the error has one.
    pub fn pos(&self) -> Option<usize> {
        match *self {
            Error::UnexpectedChar { pos, .. }
            | Error::BadNumber { pos, .. }
            | Error::UnexpectedToken { pos, .. }
            | Error::UnknownFunction { pos, .. } => Some(pos),
            Error::UnexpectedEnd | Error::UnknownVariable(_) | Error::DivisionByZero => None,
        }
    }
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Error::UnexpectedChar { ch, .. } => write!(f, "unexpected character '{ch}'"),
            Error::BadNumber { text, .. } => write!(f, "bad number '{text}'"),
            Error::UnexpectedToken { found, .. } => write!(f, "unexpected {found}"),
            Error::UnexpectedEnd => write!(f, "unexpected end of input"),
            Error::UnknownVariable(name) => write!(f, "unknown variable '{name}'"),
            Error::UnknownFunction { name, .. } => write!(f, "unknown function '{name}'"),
            Error::DivisionByZero => write!(f, "division by zero"),
        }
    }
}

impl std::error::Error for Error {}

// ---------------------------------------------------------------- parsing ---

/// A statement: `let name = expr`, or an expression.
#[derive(Debug, Clone, PartialEq)]
pub enum Stmt {
    Let(String, Expr),
    Expr(Expr),
}

struct Parser {
    tokens: Vec<Spanned>,
    next: usize,
}

impl Parser {
    fn peek(&self) -> Option<&Token> {
        self.tokens.get(self.next).map(|s| &s.token)
    }

    fn advance(&mut self) -> Option<Spanned> {
        let t = self.tokens.get(self.next).cloned();
        self.next += 1;
        t
    }

    fn unexpected(&self) -> Error {
        match self.tokens.get(self.next) {
            Some(Spanned { token, pos }) => Error::UnexpectedToken {
                pos: *pos,
                found: describe(token),
            },
            None => Error::UnexpectedEnd,
        }
    }

    fn expect(&mut self, wanted: &Token) -> Result<(), Error> {
        if self.peek() == Some(wanted) {
            self.next += 1;
            Ok(())
        } else {
            Err(self.unexpected())
        }
    }

    fn statement(&mut self) -> Result<Stmt, Error> {
        // `let` is not a keyword token; it is an identifier followed by a name and `=`.
        if let [
            Spanned {
                token: Token::Ident(kw),
                ..
            },
            Spanned {
                token: Token::Ident(name),
                ..
            },
            ..,
        ] = &self.tokens[self.next..]
            && kw == "let"
        {
            let name = name.clone();
            self.next += 2;
            self.expect(&Token::Equals)?;
            return Ok(Stmt::Let(name, self.expression(0)?));
        }
        Ok(Stmt::Expr(self.expression(0)?))
    }

    /// Precedence climbing: parses operators that bind at least as tightly
    /// as `min`.
    fn expression(&mut self, min: u8) -> Result<Expr, Error> {
        let mut lhs = self.unary()?;
        while let Some(&Token::Op(op)) = self.peek() {
            let p = op.precedence();
            if p < min {
                break;
            }
            self.next += 1;
            let next_min = if op == BinOp::Pow { p } else { p + 1 };
            let rhs = self.expression(next_min)?;
            lhs = Expr::binary(op, lhs, rhs);
        }
        Ok(lhs)
    }

    fn unary(&mut self) -> Result<Expr, Error> {
        if let Some(Token::Op(BinOp::Sub)) = self.peek() {
            self.next += 1;
            return Ok(Expr::Neg(Box::new(self.expression(3)?)));
        }
        self.primary()
    }

    fn primary(&mut self) -> Result<Expr, Error> {
        let Some(Spanned { token, pos }) = self.advance() else {
            return Err(Error::UnexpectedEnd);
        };
        match token {
            Token::Num(n) => Ok(Expr::Num(n)),
            Token::LParen => {
                let e = self.expression(0)?;
                self.expect(&Token::RParen)?;
                Ok(e)
            }
            Token::Ident(name) if self.peek() == Some(&Token::LParen) => {
                let func = Func::from_name(&name).ok_or(Error::UnknownFunction { pos, name })?;
                self.next += 1;
                let arg = self.expression(0)?;
                self.expect(&Token::RParen)?;
                Ok(Expr::Call {
                    func,
                    arg: Box::new(arg),
                })
            }
            Token::Ident(name) => Ok(Expr::Var(name)),
            other => Err(Error::UnexpectedToken {
                pos,
                found: describe(&other),
            }),
        }
    }
}

fn describe(token: &Token) -> String {
    match token {
        Token::Num(n) => format!("number {n}"),
        Token::Ident(name) => format!("name '{name}'"),
        Token::Op(op) => format!("'{}'", op.symbol()),
        Token::LParen => "'('".into(),
        Token::RParen => "')'".into(),
        Token::Equals => "'='".into(),
    }
}

pub fn parse(input: &str) -> Result<Stmt, Error> {
    let mut parser = Parser {
        tokens: tokenize(input)?,
        next: 0,
    };
    let stmt = parser.statement()?;
    if parser.next < parser.tokens.len() {
        return Err(parser.unexpected());
    }
    Ok(stmt)
}

pub fn parse_expr(input: &str) -> Result<Expr, Error> {
    match parse(input)? {
        Stmt::Expr(e) => Ok(e),
        Stmt::Let(..) => Err(Error::UnexpectedToken {
            pos: 0,
            found: "name 'let'".into(),
        }),
    }
}

// ------------------------------------------------- evaluation and rewriting ---

/// Rewrites an expression into a simpler, equivalent one: constant folding,
/// and identities such as x + 0 and x * 1.
pub fn simplify(expr: Expr) -> Expr {
    use Expr::{Binary, Neg, Num};
    match expr {
        Binary { op, lhs, rhs } => {
            let (lhs, rhs) = (simplify(*lhs), simplify(*rhs));
            match (op, lhs, rhs) {
                // Both sides known: compute it (but keep x / 0 for eval to report).
                (op, Num(a), Num(b)) if !(op == BinOp::Div && b == 0.0) => Num(apply(op, a, b)),
                (BinOp::Add, Num(z), e) | (BinOp::Add | BinOp::Sub, e, Num(z)) if z == 0.0 => e,
                (BinOp::Mul, Num(one), e) | (BinOp::Mul | BinOp::Div | BinOp::Pow, e, Num(one))
                    if one == 1.0 =>
                {
                    e
                }
                (BinOp::Mul, Num(z), _) | (BinOp::Mul, _, Num(z)) if z == 0.0 => Num(0.0),
                (BinOp::Pow, _, Num(0.0)) => Num(1.0), // a literal pattern
                (BinOp::Sub, a, b) if a == b => Num(0.0),
                (op, lhs, rhs) => Expr::binary(op, lhs, rhs),
            }
        }
        Neg(inner) => match simplify(*inner) {
            Num(n) => Num(-n),
            Neg(e) => *e, // --x is x
            e => Neg(Box::new(e)),
        },
        Expr::Call { func, arg } => match simplify(*arg) {
            Num(n) => Num(call(func, n)),
            arg => Expr::Call {
                func,
                arg: Box::new(arg),
            },
        },
        leaf @ (Num(_) | Expr::Var(_)) => leaf,
    }
}

fn apply(op: BinOp, a: f64, b: f64) -> f64 {
    match op {
        BinOp::Add => a + b,
        BinOp::Sub => a - b,
        BinOp::Mul => a * b,
        BinOp::Div => a / b,
        BinOp::Pow => a.powf(b),
    }
}

fn call(func: Func, x: f64) -> f64 {
    match func {
        Func::Sqrt => x.sqrt(),
        Func::Abs => x.abs(),
        Func::Ln => x.ln(),
    }
}

/// What running one line produced.
#[derive(Debug, Clone, PartialEq)]
pub enum Outcome {
    Value(f64),
    Assigned(String, f64),
}

/// The calculator's state: its variables.
#[derive(Debug, Default)]
pub struct Calculator {
    vars: HashMap<String, f64>,
}

impl Calculator {
    /// An associated function (no `self`): the usual way to write a constructor.
    pub fn new() -> Self {
        let mut vars = HashMap::new();
        vars.insert("pi".to_string(), std::f64::consts::PI);
        vars.insert("e".to_string(), std::f64::consts::E);
        Calculator { vars }
    }

    /// `&self`: reads the state.
    pub fn eval(&self, expr: &Expr) -> Result<f64, Error> {
        Ok(match expr {
            Expr::Num(n) => *n,
            Expr::Var(name) => *self
                .vars
                .get(name)
                .ok_or_else(|| Error::UnknownVariable(name.clone()))?,
            Expr::Neg(inner) => -self.eval(inner)?,
            Expr::Call { func, arg } => call(*func, self.eval(arg)?),
            Expr::Binary { op, lhs, rhs } => {
                let (a, b) = (self.eval(lhs)?, self.eval(rhs)?);
                if *op == BinOp::Div && b == 0.0 {
                    return Err(Error::DivisionByZero);
                }
                apply(*op, a, b)
            }
        })
    }

    /// `&mut self`: may change the state.
    pub fn run(&mut self, line: &str) -> Result<Outcome, Error> {
        match parse(line)? {
            Stmt::Let(name, expr) => {
                let value = self.eval(&expr)?;
                self.vars.insert(name.clone(), value);
                Ok(Outcome::Assigned(name, value))
            }
            Stmt::Expr(expr) => self.eval(&expr).map(Outcome::Value),
        }
    }

    /// The variables, sorted by name.
    pub fn vars(&self) -> Vec<(&str, f64)> {
        let mut v: Vec<(&str, f64)> = self.vars.iter().map(|(k, v)| (k.as_str(), *v)).collect();
        v.sort_by(|a, b| a.0.cmp(b.0));
        v
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn value(calc: &mut Calculator, line: &str) -> f64 {
        match calc.run(line) {
            Ok(Outcome::Value(v)) => v,
            other => panic!("{line}: {other:?}"),
        }
    }

    #[test]
    fn precedence_and_associativity() {
        let mut c = Calculator::new();
        assert_eq!(value(&mut c, "2 + 3 * 4"), 14.0);
        assert_eq!(value(&mut c, "(2 + 3) * 4"), 20.0);
        assert_eq!(value(&mut c, "10 - 4 - 3"), 3.0); // left: (10 - 4) - 3
        assert_eq!(value(&mut c, "2 ^ 3 ^ 2"), 512.0); // right: 2 ^ (3 ^ 2)
        assert_eq!(value(&mut c, "-2 ^ 2"), -4.0); // -(2 ^ 2)
        assert_eq!(value(&mut c, "2 * -3"), -6.0);
        assert_eq!(value(&mut c, "sqrt(16) + abs(-1)"), 5.0);
    }

    #[test]
    fn variables() {
        let mut c = Calculator::new();
        assert_eq!(c.run("let x = 4"), Ok(Outcome::Assigned("x".into(), 4.0)));
        assert_eq!(value(&mut c, "x * x"), 16.0);
        assert_eq!(c.run("y + 1"), Err(Error::UnknownVariable("y".into())));
        assert!(c.vars().iter().any(|&(name, v)| name == "x" && v == 4.0));
    }

    #[test]
    fn errors_with_positions() {
        let mut c = Calculator::new();
        assert_eq!(c.run("2 * (3 +"), Err(Error::UnexpectedEnd));
        assert_eq!(
            c.run("2 $ 3"),
            Err(Error::UnexpectedChar { pos: 2, ch: '$' })
        );
        assert_eq!(
            c.run("1 2"),
            Err(Error::UnexpectedToken {
                pos: 2,
                found: "number 2".into()
            })
        );
        assert_eq!(
            c.run("1.2.3"),
            Err(Error::BadNumber {
                pos: 0,
                text: "1.2.3".into()
            })
        );
        assert_eq!(
            c.run("cos(0)"),
            Err(Error::UnknownFunction {
                pos: 0,
                name: "cos".into()
            })
        );
        assert_eq!(c.run("1 / (2 - 2)"), Err(Error::DivisionByZero));
        assert_eq!(c.run("2 * (3 +").unwrap_err().pos(), None);
    }

    #[test]
    fn display_round_trips() {
        for text in [
            "1 + 2 * 3",
            "(1 + 2) * 3",
            "a - (b - c)",
            "a - b - c",
            "2 ^ 3 ^ 2",
            "(2 ^ 3) ^ 2",
            "-(a + b)",
            "-x ^ 2",
            "sqrt(x + 1)",
        ] {
            let e = parse_expr(text).unwrap();
            assert_eq!(e.to_string(), text);
            assert_eq!(parse_expr(&e.to_string()).unwrap(), e);
        }
    }

    #[test]
    fn simplification() {
        let s = |t: &str| simplify(parse_expr(t).unwrap()).to_string();
        assert_eq!(s("x * 1 + 0"), "x");
        assert_eq!(s("2 * 3 + x"), "6 + x");
        assert_eq!(s("0 * (x + y)"), "0");
        assert_eq!(s("--x"), "x");
        assert_eq!(s("(x + 1) - (x + 1)"), "0");
        assert_eq!(s("x ^ 0"), "1");
        assert_eq!(s("y / 0"), "y / 0"); // left for eval to report
        assert_eq!(s("sqrt(9) * y"), "3 * y");
    }
}
