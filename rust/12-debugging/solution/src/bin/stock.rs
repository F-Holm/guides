//! stock: applies a day's sales to the stock, and flags the items to reorder.
//! A sale larger than the stock is refused (exit status 1).
use std::process::ExitCode;

struct Item {
    name: &'static str,
    stock: u32,
    reorder_at: u32,
}

fn sell(item: &mut Item, quantity: u32) -> Result<(), String> {
    item.stock = item.stock.checked_sub(quantity).ok_or_else(|| {
        format!(
            "cannot sell {quantity} {}: only {} in stock",
            item.name, item.stock
        )
    })?;
    Ok(())
}

fn main() -> ExitCode {
    let mut items = vec![
        Item {
            name: "bolts",
            stock: 120,
            reorder_at: 50,
        },
        Item {
            name: "nuts",
            stock: 40,
            reorder_at: 30,
        },
        Item {
            name: "washers",
            stock: 8,
            reorder_at: 10,
        },
    ];
    let sales = [("bolts", 80), ("nuts", 5), ("washers", 10), ("bolts", 30)];
    let mut failed = false;
    for (name, quantity) in sales {
        let item = items
            .iter_mut()
            .find(|i| i.name == name)
            .expect("every sale is of a known item");
        if let Err(e) = sell(item, quantity) {
            eprintln!("stock: {e}");
            failed = true;
        }
    }
    for i in &items {
        let flag = if i.stock <= i.reorder_at {
            "  reorder"
        } else {
            ""
        };
        println!("{:<8} {:>5}{flag}", i.name, i.stock);
    }
    if failed {
        ExitCode::FAILURE
    } else {
        ExitCode::SUCCESS
    }
}
