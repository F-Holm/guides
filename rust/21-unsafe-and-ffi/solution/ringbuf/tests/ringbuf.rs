//! Run these with Miri too: `cargo +nightly miri test -p ringbuf`.
use std::collections::VecDeque;
use std::rc::Rc;

use ringbuf::RingBuf;

#[test]
fn wraps_around() {
    let mut q = RingBuf::new(3);
    for i in 0..3 {
        q.push(i.to_string()).unwrap();
    }
    assert_eq!(q.push("full".into()), Err("full".to_string()));
    assert_eq!(q.pop().as_deref(), Some("0"));
    q.push("3".into()).unwrap(); // in slot 0
    assert_eq!(format!("{q:?}"), r#"["1", "2", "3"]"#);
    q.get_mut(2).unwrap().push('!');
    assert_eq!(q.get(2).unwrap(), "3!");
    assert_eq!(q.get(3), None);
}

/// Every value is dropped exactly once, wherever it is.
#[test]
fn drops_each_value_once() {
    let value = Rc::new(());
    let mut q = RingBuf::new(4);
    for _ in 0..3 {
        q.push(Rc::clone(&value)).unwrap();
    }
    drop(q.pop());
    q.push(Rc::clone(&value)).unwrap();
    q.push(Rc::clone(&value)).unwrap(); // wrapped
    assert_eq!(Rc::strong_count(&value), 5);
    assert!(q.push(Rc::clone(&value)).is_err());
    drop(q);
    assert_eq!(Rc::strong_count(&value), 1);
}

#[test]
fn zero_sized_and_aligned_types() {
    let mut q = RingBuf::new(usize::MAX);
    q.push(()).unwrap();
    q.push(()).unwrap();
    assert_eq!((q.pop(), q.len()), (Some(()), 1));

    #[derive(Debug)]
    #[repr(align(64))]
    struct Aligned(u8);
    let mut q = RingBuf::new(2);
    q.push(Aligned(7)).unwrap();
    let a = q.get(0).unwrap();
    assert_eq!((a.0, std::ptr::from_ref(a).addr() % 64), (7, 0));
}

#[test]
fn can_be_sent_to_a_thread() {
    let mut q = RingBuf::new(2);
    q.push(String::from("hi")).unwrap();
    assert_eq!(
        std::thread::spawn(move || q.pop())
            .join()
            .unwrap()
            .as_deref(),
        Some("hi")
    );
}

/// A long sequence of random operations, compared with the standard queue.
#[test]
fn behaves_like_vecdeque() {
    let (mut q, mut model) = (RingBuf::new(5), VecDeque::new());
    let mut seed = 42u32;
    for step in 0..2000 {
        seed = seed.wrapping_mul(1_103_515_245).wrapping_add(12345);
        if (seed >> 16) % 5 < 3 {
            let accepted = q.push(Box::new(step)).is_ok();
            assert_eq!(accepted, model.len() < 5);
            if accepted {
                model.push_back(Box::new(step));
            }
        } else {
            assert_eq!(q.pop(), model.pop_front());
        }
        assert!(q.iter().eq(model.iter()));
    }
}

#[test]
#[should_panic(expected = "capacity overflow")]
fn absurd_capacity() {
    let _ = RingBuf::<u64>::new(usize::MAX);
}
