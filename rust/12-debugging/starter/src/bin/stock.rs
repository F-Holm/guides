//! stock: applies a day's sales to the stock, and flags the items to reorder.
struct Item {
    name: &'static str,
    stock: u32,
    reorder_at: u32,
}

fn sell(item: &mut Item, quantity: u32) {
    item.stock -= quantity;
}

fn main() {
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
    for (name, quantity) in sales {
        let item = items.iter_mut().find(|i| i.name == name).unwrap();
        sell(item, quantity);
    }
    for i in &items {
        let flag = if i.stock <= i.reorder_at {
            "  reorder"
        } else {
            ""
        };
        println!("{:<8} {:>5}{flag}", i.name, i.stock);
    }
}
