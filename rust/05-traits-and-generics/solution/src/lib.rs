//! A tiny expense ledger, to practice traits and generics:
//!
//! - [`Money`] gets its behavior from standard traits (`FromStr`, `Display`,
//!   `Add`, `Sum`, ...);
//! - [`Row`] is our own trait: anything that can be a row of a [`Table`];
//! - [`Render`] is used as a trait object, chosen at run time;
//! - [`total_by`] is generic over the item, the key and the value.

mod money;

pub use money::{Money, ParseMoneyError};

use std::collections::BTreeMap;
use std::fmt;
use std::ops::Add;
use std::str::FromStr;

/// Something that can be shown as a row of a table.
pub trait Row {
    /// An associated constant: each implementing type has its own headers.
    const HEADERS: &'static [&'static str];

    /// The cells, in the order of HEADERS.
    fn cells(&self) -> Vec<String>;

    /// Which columns hold numbers (right-aligned by text renderers). A default
    /// method: implementations may override it, or keep this one.
    fn numeric(column: usize) -> bool {
        let _ = column;
        false
    }
}

/// Rows already turned into text. Built from any `Row` type.
#[derive(Debug, Clone, PartialEq)]
pub struct Table {
    pub headers: Vec<String>,
    pub numeric: Vec<bool>,
    pub rows: Vec<Vec<String>>,
}

impl Table {
    /// Generic: compiled once for each `T` it is used with (monomorphization).
    pub fn from_rows<T: Row>(items: &[T]) -> Table {
        Table {
            headers: T::HEADERS.iter().map(|h| h.to_string()).collect(),
            numeric: (0..T::HEADERS.len()).map(T::numeric).collect(),
            rows: items.iter().map(Row::cells).collect(),
        }
    }
}

/// Turns a table into text. Used through `Box<dyn Render>`: the format is
/// chosen at run time, so the type cannot be known at compile time.
pub trait Render {
    fn render(&self, table: &Table) -> String;
}

pub struct Csv;
pub struct Markdown;
pub struct Text;

impl Render for Csv {
    fn render(&self, table: &Table) -> String {
        // Quote a field when it contains a comma, a quote or a newline.
        fn field(s: &str) -> String {
            if s.contains([',', '"', '\n']) {
                format!("\"{}\"", s.replace('"', "\"\""))
            } else {
                s.to_string()
            }
        }
        let mut out = String::new();
        for row in std::iter::once(&table.headers).chain(&table.rows) {
            let fields: Vec<String> = row.iter().map(|c| field(c)).collect();
            out.push_str(&fields.join(","));
            out.push('\n');
        }
        out
    }
}

impl Render for Markdown {
    fn render(&self, table: &Table) -> String {
        let line = |cells: &[String]| format!("| {} |\n", cells.join(" | "));
        let rule: Vec<String> = table
            .numeric
            .iter()
            .map(|&n| {
                if n {
                    "---:".to_string()
                } else {
                    "---".to_string()
                }
            })
            .collect();
        let mut out = line(&table.headers) + &line(&rule);
        for row in &table.rows {
            out += &line(
                &row.iter()
                    .map(|c| c.replace('|', "\\|"))
                    .collect::<Vec<_>>(),
            );
        }
        out
    }
}

impl Render for Text {
    fn render(&self, table: &Table) -> String {
        let columns = table.headers.len();
        let width = |i: usize| {
            std::iter::once(&table.headers)
                .chain(&table.rows)
                .map(|r| r[i].chars().count())
                .max()
                .unwrap_or(0)
        };
        let widths: Vec<usize> = (0..columns).map(width).collect();
        let line = |cells: &[String]| {
            let padded: Vec<String> = cells
                .iter()
                .enumerate()
                .map(|(i, c)| {
                    if table.numeric[i] {
                        format!("{c:>w$}", w = widths[i])
                    } else {
                        format!("{c:<w$}", w = widths[i])
                    }
                })
                .collect();
            padded.join("  ").trim_end().to_string() + "\n"
        };
        let mut out = line(&table.headers);
        out += &line(&widths.iter().map(|w| "-".repeat(*w)).collect::<Vec<_>>());
        for row in &table.rows {
            out += &line(row);
        }
        out
    }
}

/// The renderer for a format name. Each arm returns a different type; boxing
/// them as `dyn Render` gives them one type.
pub fn renderer(format: &str) -> Option<Box<dyn Render>> {
    match format {
        "csv" => Some(Box::new(Csv)),
        "md" | "markdown" => Some(Box::new(Markdown)),
        "text" => Some(Box::new(Text)),
        _ => None,
    }
}

/// Sums `value(item)` for each distinct `key(item)`, sorted by key.
///
/// Generic over the item type `T`, the key `K` and the value `V`. The
/// `where` clause says what the function needs from them, and nothing more:
/// any key that can be ordered and cloned, any value that can be added.
///
/// ```
/// let words = ["apple", "avocado", "banana"];
/// let by_letter = ledger::total_by(&words, |w| w.chars().next().unwrap(), |w| w.len());
/// assert_eq!(by_letter, [('a', 12), ('b', 6)]);
/// ```
pub fn total_by<T, K, V>(items: &[T], key: impl Fn(&T) -> K, value: impl Fn(&T) -> V) -> Vec<(K, V)>
where
    K: Ord,
    V: Add<Output = V> + Default + Copy,
{
    let mut totals: BTreeMap<K, V> = BTreeMap::new();
    for item in items {
        let total = totals.entry(key(item)).or_default();
        *total = *total + value(item);
    }
    totals.into_iter().collect()
}

/// One expense: a line `date,category,amount,note` of the input.
#[derive(Debug, Clone, PartialEq)]
pub struct Expense {
    pub date: String,
    pub category: String,
    pub amount: Money,
    pub note: String,
}

impl Row for Expense {
    const HEADERS: &'static [&'static str] = &["date", "category", "amount", "note"];

    fn cells(&self) -> Vec<String> {
        vec![
            self.date.clone(),
            self.category.clone(),
            self.amount.to_string(),
            self.note.clone(),
        ]
    }

    fn numeric(column: usize) -> bool {
        column == 2
    }
}

impl FromStr for Expense {
    type Err = String;

    fn from_str(line: &str) -> Result<Self, Self::Err> {
        let mut parts = line.splitn(4, ',').map(str::trim);
        let (Some(date), Some(category), Some(amount)) = (parts.next(), parts.next(), parts.next())
        else {
            return Err("expected date,category,amount[,note]".into());
        };
        Ok(Expense {
            date: date.into(),
            category: category.into(),
            amount: amount.parse().map_err(|e: ParseMoneyError| e.to_string())?,
            note: parts.next().unwrap_or("").into(),
        })
    }
}

/// A total per category: a second `Row` type, rendered by the same code.
#[derive(Debug, Clone, PartialEq)]
pub struct Summary {
    pub category: String,
    pub count: usize,
    pub total: Money,
}

impl Row for Summary {
    const HEADERS: &'static [&'static str] = &["category", "count", "total"];

    fn cells(&self) -> Vec<String> {
        vec![
            self.category.clone(),
            self.count.to_string(),
            self.total.to_string(),
        ]
    }

    fn numeric(column: usize) -> bool {
        column > 0
    }
}

pub fn summarize(expenses: &[Expense]) -> Vec<Summary> {
    let totals = total_by(expenses, |e| e.category.clone(), |e| e.amount);
    let counts = total_by(expenses, |e| e.category.clone(), |_| 1usize);
    totals
        .into_iter()
        .zip(counts)
        .map(|((category, total), (_, count))| Summary {
            category,
            count,
            total,
        })
        .collect()
}

/// `Display` for a whole table, through any renderer: `{}` uses Text.
impl fmt::Display for Table {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&Text.render(self))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn sample() -> Vec<Expense> {
        [
            "2026-01-03,food,12.50,Lunch",
            "2026-01-04,rent,800,",
            "2026-01-05,food,7.25,Coffee, cake",
        ]
        .iter()
        .map(|l| l.parse().unwrap())
        .collect()
    }

    #[test]
    fn parse_expense() {
        let e = &sample()[2];
        assert_eq!(e.amount, Money::from_cents(725));
        assert_eq!(e.note, "Coffee, cake"); // splitn(4): the note may contain commas
        assert!("2026-01-03,food".parse::<Expense>().is_err());
        assert_eq!(
            "d,c,1.234".parse::<Expense>(),
            Err("invalid amount \"1.234\" (expected e.g. 12.50)".into())
        );
    }

    #[test]
    fn summary() {
        let s = summarize(&sample());
        assert_eq!(
            s,
            [
                Summary {
                    category: "food".into(),
                    count: 2,
                    total: Money::from_cents(1975)
                },
                Summary {
                    category: "rent".into(),
                    count: 1,
                    total: Money::from_cents(80000)
                },
            ]
        );
    }

    #[test]
    fn renderers() {
        let table = Table::from_rows(&summarize(&sample()));
        assert_eq!(
            renderer("csv").unwrap().render(&table),
            "category,count,total\nfood,2,19.75\nrent,1,800.00\n"
        );
        assert_eq!(
            renderer("md").unwrap().render(&table),
            "| category | count | total |\n| --- | ---: | ---: |\n| food | 2 | 19.75 |\n| rent | 1 | 800.00 |\n"
        );
        assert_eq!(
            table.to_string(),
            "category  count   total\n--------  -----  ------\nfood          2   19.75\nrent          1  800.00\n"
        );
        assert!(renderer("pdf").is_none());
        let csv = Csv.render(&Table::from_rows(&sample()[2..]));
        assert!(csv.ends_with("food,7.25,\"Coffee, cake\"\n"), "{csv}");
    }

    #[test]
    fn total_by_is_generic() {
        let xs = [1.5f64, 2.5, 3.0];
        assert_eq!(
            total_by(&xs, |x| *x > 2.0, |x| *x),
            [(false, 1.5), (true, 5.5)]
        );
    }
}
