use std::ops::ControlFlow::{Break, Continue};
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::rc::Rc;

use csv::{Error, Reader, parse};

#[test]
fn quotes_separators_and_line_ends() {
    let rows = parse("a;\"x;\"\"y\"\"\"\r\n\r\n;\nlast;", b';').unwrap();
    assert_eq!(rows, [["a", "x;\"y\""], ["", ""], ["last", ""]]);
    assert_eq!(parse("", b',').unwrap(), Vec::<Vec<String>>::new());
}

#[test]
fn errors() {
    assert_eq!(parse("a\"b", b','), Err(Error::Quote));
    assert_eq!(parse("\"open", b','), Err(Error::Quote));
    assert_eq!(Error::Quote.to_string(), "misplaced or unclosed quote");
    assert_eq!(Error::Unknown(99).to_string(), "unknown error");
}

#[test]
fn pieces_can_end_anywhere() {
    let text = "uno,\"señal, dos\"\ntres,\"a\"\"b\"\n";
    let whole = parse(text, b',').unwrap();
    for size in 1..text.len() {
        let mut rows = Vec::new();
        let mut reader = Reader::new(b',', |row| {
            rows.push(
                row.fields()
                    .map(|f| String::from_utf8(f.to_vec()).unwrap())
                    .collect::<Vec<_>>(),
            );
            Continue(())
        })
        .unwrap();
        for piece in text.as_bytes().chunks(size) {
            reader.feed(piece).unwrap();
        }
        reader.finish().unwrap();
        assert_eq!(rows, whole, "pieces of {size}");
    }
}

#[test]
fn the_callback_can_stop() {
    let mut seen = 0;
    let mut reader = Reader::new(b',', |_| {
        seen += 1;
        if seen == 2 { Break(()) } else { Continue(()) }
    })
    .unwrap();
    assert_eq!(reader.feed(b"1\n2\n3\n"), Err(Error::Stopped));
    assert_eq!(reader.feed(b"4\n"), Err(Error::Stopped));
    drop(reader);
    assert_eq!(seen, 2);
}

#[test]
fn a_panic_crosses_the_c_code_safely() {
    let token = Rc::new(());
    let captured = Rc::clone(&token);
    let mut reader = Reader::new(b',', move |row| {
        let _keep = &captured;
        assert_ne!(row.fields().len(), 3, "three fields!");
        Continue(())
    })
    .unwrap();
    reader.feed(b"1,2\n").unwrap();
    let payload = catch_unwind(AssertUnwindSafe(|| reader.feed(b"1,2,3\n"))).unwrap_err();
    assert!(
        payload
            .downcast_ref::<String>()
            .unwrap()
            .contains("three fields!")
    );
    assert_eq!(reader.feed(b"1,2\n"), Err(Error::Stopped));
    drop(reader);
    assert_eq!(Rc::strong_count(&token), 1, "the closure was dropped");
}
