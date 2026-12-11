# 06 · Collections and iterators

## Goals

- Pick the right standard collection: `Vec`, `VecDeque`, `HashMap`, `BTreeMap`, `HashSet`, `BinaryHeap`.
- Process data with iterator chains: adapters, consumers, and `collect`.
- Understand closures: what they capture, and the `Fn`, `FnMut` and `FnOnce` traits.
- Write an iterator of your own.

## The collections

| Collection | What it is | Use it for |
|------------|------------|-----------|
| `Vec<T>` | a growable array | the default: lists, stacks, buffers |
| `VecDeque<T>` | a ring buffer | queues: push and pop at both ends in O(1) |
| `HashMap<K, V>` | a hash table | lookup by key, any order |
| `BTreeMap<K, V>` | a B-tree | lookup by key, **sorted** iteration, ranges |
| `HashSet<T>`, `BTreeSet<T>` | the same, keys only | uniqueness, membership |
| `BinaryHeap<T>` | a max-heap | the largest element next: priority queues, top-k |

`std::collections` documents the cost of each operation. `LinkedList` exists, but `Vec` or `VecDeque` is faster for almost every use.

### `Vec`

A `Vec` is a pointer, a capacity and a length. When `push` finds it full, it reallocates to a larger buffer and moves the elements:

```
capacities: [0, 4, 8, 16, 32, 64, 128]
```

`Vec::with_capacity(n)` allocates once when you know the size in advance. Remember exercise 02: a reallocation is why you cannot hold a reference into a `Vec` while pushing to it.

Methods worth knowing: `sort`, `sort_unstable` (faster, does not keep the order of equal elements), `sort_by_key`, `binary_search`, `dedup`, `retain`, `drain`, `extend`, `truncate`, `swap_remove` (O(1), but changes the order). Slices add `windows(n)`, `chunks(n)`, `split_at`, `contains`, `iter().rev()`.

### `HashMap` and the entry API

```rust
let mut counts = HashMap::new();
for item in items {
    *counts.entry(item).or_insert(0) += 1;     // one lookup, whether the key exists or not
}
```

`entry` returns either an occupied or a vacant entry. `or_insert`, `or_insert_with` and `or_default` fill a vacant one. That is one hash computation, instead of `contains_key` + `insert` + `get_mut`.

The iteration order of a `HashMap` is **unspecified, and changes between runs**. Two runs of the same program:

```
hashmap order: ["d", "a", "c", "b"]
hashmap order: ["c", "a", "b", "d"]
```

The default hasher (SipHash) is seeded randomly in each process, so that an attacker cannot choose keys that all collide and make each lookup O(n). For output that must be stable, use a `BTreeMap`, or sort. `logstat` collects its per-status and per-method counts into `BTreeMap`s for this reason.

### `BinaryHeap` and `Reverse`

`BinaryHeap` pops the **largest** element. `std::cmp::Reverse` inverts the order, which turns it into a min-heap. `top_k` keeps a min-heap of the `k` best counts seen so far, and evicts the smallest when a better one arrives. That is O(n log k), instead of the O(n log n) of sorting all n counts.

### `VecDeque` as a sliding window

`busiest_window` keeps the timestamps of the last 60 seconds. New ones enter at the back, and old ones leave at the front:

```rust
inside.push_back(t);
while let Some(&first) = inside.front() {
    if first > t - window { break; }
    inside.pop_front();
}
```

## Iterators

An iterator is anything that implements one method:

```rust
pub trait Iterator {
    type Item;
    fn next(&mut self) -> Option<Self::Item>;
    // ... and about 75 provided methods built on next()
}
```

Collections give out three kinds:

| Call | Yields | The collection |
|------|--------|----------------|
| `v.iter()` | `&T` | is borrowed |
| `v.iter_mut()` | `&mut T` | is borrowed mutably |
| `v.into_iter()` (and `for x in v`) | `T` | is consumed |

### Adapters and consumers

**Adapters** wrap an iterator in another one: `map`, `filter`, `filter_map`, `flat_map`, `enumerate`, `zip`, `chain`, `take`, `skip`, `take_while`, `peekable`, `rev`, `inspect`. **Consumers** drive the chain and produce a result: `collect`, `sum`, `count`, `fold`, `min_by_key`, `max_by`, `any`, `all`, `find`, `position`, `partition`, `for_each`.

```rust
let unique_clients = entries.iter().map(|e| e.ip.as_str()).collect::<HashSet<_>>().len();
let bytes: u64 = entries.iter().map(|e| e.bytes).sum();
let by_class = entries.iter().fold(BTreeMap::new(), |mut m, e| {
    *m.entry(e.status / 100 * 100).or_insert(0) += 1;
    m
});
```

**Iterators are lazy**: an adapter does nothing until a consumer asks for items. The compiler warns when a chain is never consumed:

```
warning: unused `Map` that must be used
3 |     v.iter().map(|x| println!("{x}"));
  = note: iterators are lazy and do nothing unless consumed
```

Laziness also means that a chain processes one item at a time, end to end, and stops as soon as the consumer has enough. With `inspect` printing each step:

```rust
let total: i32 = [1, 2, 3, 4, 5, 6].iter()
    .inspect(|x| eprintln!("  saw {x}"))
    .filter(|&&x| x % 2 == 0)
    .inspect(|x| eprintln!("  kept {x}"))
    .take(2)
    .sum();
```
```
  saw 1
  saw 2
  kept 2
  saw 3
  saw 4
  kept 4
total 6
```

5 and 6 are never looked at. No intermediate `Vec` is created either. After optimization, such a chain usually compiles to the same loop you would write by hand ("zero-cost abstraction"), often without bounds checks.

### `collect` builds many things

`collect` builds any type that implements `FromIterator`: `Vec`, `HashMap` (from pairs), `HashSet`, `String` (from `char`s or `&str`s), `BTreeMap`, and also `Result` and `Option`:

```rust
let all: Result<Vec<Entry>, ParseError> = entries(&text).collect();   // stops at the first Err
let (ok, bad): (Vec<_>, Vec<_>) = entries(&text).partition(Result::is_ok);
```

Say which collection you want with a type annotation, or with the "turbofish": `collect::<Vec<_>>()`.

## Closures

A closure is an anonymous function that can **capture** variables from where it is defined:

```rust
let threshold = 400;
let errors = entries.iter().filter(|e| e.status >= threshold).count();   // captures threshold
```

How a closure uses what it captures decides which traits it implements:

| Trait | The closure | Can be called |
|-------|-------------|---------------|
| `Fn` | only reads its captures | many times, even concurrently |
| `FnMut` | changes its captures | many times, one call at a time |
| `FnOnce` | moves a capture out (gives it away) | once |

`parse_time` uses an `FnMut`: `let mut num = || it.next()?.parse::<i64>().ok();` advances the iterator it captured on each call.

`move` makes a closure take ownership of its captures, instead of borrowing them. A closure needs this when it must outlive the current scope: a thread (exercise 11), or a closure returned from a function.

Functions that take closures choose the least demanding bound they can: `map` takes `FnMut`, and `Option::map` takes `FnOnce`.

## Writing an iterator

Implement `next`, and get all the adapters for free:

```rust
pub struct Entries<'a, I: Iterator<Item = &'a str>> {
    lines: I,
    line: usize,
}

impl<'a, I: Iterator<Item = &'a str>> Iterator for Entries<'a, I> {
    type Item = Result<Entry, ParseError>;

    fn next(&mut self) -> Option<Self::Item> {
        loop {
            let text = self.lines.next()?;      // the end of the input is our end
            self.line += 1;
            if text.trim().is_empty() { continue; }
            let line = self.line;
            return Some(parse_line(text).map_err(|reason| ParseError { line, reason }));
        }
    }
}
```

`entries(text).filter_map(Result::ok).count()`, `.partition(...)` and `.collect::<Result<Vec<_>, _>>()` then work on it with no extra code.

## Debugging tips

- **`.inspect(|x| eprintln!("{x:?}"))`** between two adapters shows what flows through a chain, without changing it.
- **Break a long chain** into named intermediate `Vec`s while debugging: each one can then be printed, or examined in the debugger.
- **In the debugger**, `rust-gdb` prints collections with their contents: `Vec(size=3) = {...}`, `HashMap(size=2) = {["pi"] = ...}`. Iterator adapters print as nested structs (`Filter { iter: Map { ... } }`), which is rarely useful. Stop inside the closure instead: `break lib.rs:<line>` works on closure bodies.
- **Order-dependent output** that changes between runs comes from a `HashMap`. Sort it, or use a `BTreeMap`.
- **Slow code?** Look for `collect()` followed by `iter()` again, `clone()` inside a chain, and `contains` on a `Vec` inside a loop (O(n²): use a `HashSet`).

## Common pitfalls

- Expecting a `HashMap` to iterate in insertion or key order.
- An iterator chain that is never consumed (the compiler warns), or one consumed twice. An iterator is used up after one pass: create a new one.
- `.iter()` where `.into_iter()` would avoid clones, or the reverse, when the collection is still needed.
- `v.iter().count()` instead of `v.len()`.
- Calling `sort` to get the k largest elements: use a heap, or `select_nth_unstable`.
- Indexing in a loop (`for i in 0..v.len()`) when `iter()`, `enumerate()`, `zip()` or `windows()` would say what you mean.

## Further reading

- *The Rust Programming Language*, chapters 8 (collections) and 13 (closures and iterators)
- `std::collections` (with its table of costs), `std::iter::Iterator` (every adapter, with examples)
- The `itertools` crate: `group_by`, `sorted`, `join`, and many more adapters
