# 08 · STL containers and algorithms

## Goals

- Choose the right container by the operations you need and their complexity.
- Use iterators, and the algorithms in `<algorithm>` and `<numeric>`, instead of hand-written loops.
- Use the `std::ranges` versions, with projections.
- Know which operations **invalidate** iterators, references and pointers.

## Sequence containers

| Container | Layout | Fast | Slow |
|-----------|--------|------|------|
| `std::vector<T>` | contiguous, growable | indexing, `push_back`, iteration | insert/erase in the middle (O(N)) |
| `std::array<T, N>` | contiguous, fixed size, no heap | everything; size known at compile time | cannot grow |
| `std::deque<T>` | blocks of elements | `push_front` and `push_back` | not contiguous |
| `std::list<T>` | doubly linked nodes | insert/erase anywhere with an iterator, `splice` | everything else: one allocation per element, cache misses |
| `std::string` | contiguous `char`s, small string optimization | like `vector<char>` | |

**Default to `std::vector`.** Contiguous memory is so cache-friendly that a vector often beats a list, even for insertions in the middle, until the elements get large or numerous.

```cpp
std::vector<int> v;
v.reserve(1000);          // one allocation instead of ~10 as it grows
v.push_back(1);
v.emplace_back(2);        // constructs in place (exercise 06)
v.resize(10);             // value-initializes the new elements (0)
v.erase(v.begin());       // shifts everything left: O(N)
std::erase(v, 0);         // C++20: remove every 0 (the erase-remove idiom, in one call)
```

## Associative containers

| Container | Implementation | Lookup | Ordered? |
|-----------|----------------|--------|----------|
| `std::map<K, V>`, `std::set<K>` | balanced binary tree (red-black) | O(log N) | yes: iteration is sorted, `lower_bound`/`upper_bound` work |
| `std::unordered_map<K, V>`, `std::unordered_set<K>` | hash table | O(1) average | no |
| `std::multimap`, `std::multiset` (and unordered versions) | as above, with duplicate keys | | |
| `std::flat_map`, `std::flat_set` (C++23) | sorted vectors | O(log N), cache-friendly | yes; insertion is O(N) |

```cpp
std::map<int, std::size_t> by_status;
++by_status[404];                       // operator[] inserts a value-initialized V (0) if missing
by_status.at(500);                      // throws std::out_of_range if missing
if (by_status.contains(200)) { ... }    // C++20
if (auto it = by_status.find(200); it != by_status.end()) use(it->second);
by_status.try_emplace(301, 0);          // inserts only if missing; never overwrites
for (const auto &[status, count] : by_status) { ... }   // sorted by key
```

- `operator[]` **inserts** on a miss, so it cannot be used on a `const` map. Use `find`, `contains` or `at` to only read.
- An `unordered_map` needs `std::hash<K>` and `==` for its key type; a `map` needs `<` (or a comparator).
- `reserve(n)` on an unordered container avoids rehashing while it grows.

The solution's `lookup_bench` performs the same 200 000 lookups in each structure. The numbers below come from one run on one machine; compare the ratios, not the times:

```
20000 keys, 200000 lookups
std::map::contains               16.474 ms   (found 99814)
std::unordered_map::contains      2.990 ms   (found 99814)
sorted vector binary_search       9.519 ms   (found 99814)
unsorted vector std::find      1018.747 ms   (found 99814)
```

## Container adaptors

`std::stack`, `std::queue` and `std::priority_queue` restrict another container (by default `deque`, `deque` and `vector`) to a smaller interface. A `priority_queue` is a binary **heap**: `top()` is the largest element by default; pass `std::greater<>` or a custom comparator for a min-heap. The solution keeps the N slowest requests in a bounded min-heap of size N: O(log N) per element, and O(N) memory, however long the log.

## Iterators

An iterator is a generalized pointer: `*it`, `++it`, `it == end`. Containers expose `begin()`/`end()` (a half-open range `[begin, end)`), and algorithms take iterator pairs or, with `std::ranges`, whole containers.

| Category | Operations | Examples |
|----------|-----------|----------|
| input/forward | `*`, `++` (forward: several passes) | `std::forward_list`, `std::unordered_map`, streams |
| bidirectional | also `--` | `std::list`, `std::map`, `std::set` |
| random access | also `it + n`, `it[n]`, `<` | `std::deque` |
| contiguous | also memory is contiguous | `std::vector`, `std::array`, `std::string` |

Algorithms require a minimum category: `std::sort` needs random access, so `std::sort(list.begin(), list.end())` does not compile. Use `list.sort()` instead.

### Iterator invalidation

| Container | Invalidates |
|-----------|-------------|
| `vector` | `push_back` and `insert` invalidate **everything** if they reallocate (size == capacity), otherwise everything from the insertion point; `erase` invalidates from the erased point on |
| `deque` | inserting at either end invalidates all iterators but **no references**; inserting in the middle invalidates everything |
| `list`, `map`, `set` | only iterators to the erased elements |
| `unordered_*` | a rehash invalidates all iterators, but no references |

```cpp
for (auto it = v.begin(); it != v.end(); ++it)
    if (*it < 0) v.push_back(-*it);     // BUG: may reallocate: `it` dangles
```

## Algorithms

```cpp
#include <algorithm>
#include <numeric>

std::ranges::sort(v);                                     // ascending
std::ranges::sort(people, {}, &Person::age);              // with a projection: by age
std::ranges::sort(v, std::greater<>{});                   // descending
auto it = std::ranges::find(v, 42);
auto n = std::ranges::count_if(v, [](int x) { return x % 2 == 0; });
bool ok = std::ranges::all_of(v, [](int x) { return x >= 0; });
std::ranges::transform(reqs, out.begin(), &Request::ms);  // a pointer to member works as a function
auto [lo, hi] = std::ranges::minmax(v);
long total = std::accumulate(v.begin(), v.end(), 0L);     // <numeric>; mind the type of the initial value
auto bytes = std::transform_reduce(reqs.begin(), reqs.end(), std::uint64_t{0}, std::plus<>{},
                                   [](const Request &r) { return r.bytes; });
```

Some algorithms that are easy to miss:

| Need | Algorithm | Cost |
|------|-----------|------|
| the top k of N, sorted | `std::partial_sort` | O(N log k) |
| the k-th element (median, percentile) | `std::nth_element` | O(N) average |
| search a sorted range | `std::binary_search`, `std::lower_bound`, `std::equal_range` | O(log N) |
| remove duplicates | `std::ranges::sort`, then `std::ranges::unique` + `erase` | |
| set operations on sorted ranges | `std::set_intersection`, `set_union`, `set_difference` | O(N + M) |
| a heap in a vector | `std::make_heap`, `push_heap`, `pop_heap` | |
| shuffle | `std::ranges::shuffle(v, rng)` | |

`std::remove`/`std::remove_if` do **not** remove anything: they move the kept elements forward, and return the new logical end. Erase the tail yourself, or use C++20's `std::erase`/`std::erase_if`, which do both.

`nth_element`, `partial_sort` and `sort` reorder their input. The solution's `percentile` takes the vector **by value**, so the caller's data is untouched.

## Formatting containers

C++23's `std::format`/`std::print` print ranges directly:

```cpp
std::println("{}", std::set<std::string>{"b", "a"});   // {"a", "b"}
std::println("{}", std::vector{1, 2, 3});              // [1, 2, 3]
std::println("{}", std::map<int, char>{{1, 'x'}});     // {1: 'x'}
```

## Debugging tips

- GDB and LLDB ship **pretty-printers** for libstdc++ (and LLDB formatters for libc++): `print by_status` shows `std::map with 6 elements = {[200] = 6, ...}`, not the tree nodes. `print v[3]` calls `operator[]`. In gdb, `print *v._M_impl._M_start@v.size()` reads the raw array; `p/r v` disables the pretty-printer.
- Debug mode: `-D_GLIBCXX_DEBUG` (libstdc++) or `-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG` (libc++) checks out-of-range indexes, invalidated iterators, unsorted input to `binary_search`, and more, at run time. `_GLIBCXX_DEBUG` changes the ABI: rebuild everything with it.
- `-D_GLIBCXX_ASSERTIONS` is a cheap subset (bounds checks on `operator[]`, `front()` on an empty container, and so on) suitable even for release builds (Fedora builds its packages with it). Since GCC 15, libstdc++ enables it by default when not optimizing (`-O0`).
- ASan catches dangling iterators that point to freed memory (`heap-use-after-free` after a reallocation).

## Common pitfalls

- `operator[]` on a map to test for a key: it inserts.
- Keeping an iterator, a pointer or a reference across a `push_back`.
- `std::remove` without `erase`.
- `std::accumulate(v.begin(), v.end(), 0)` on doubles or 64-bit values: the result type is that of `0` (`int`).
- `v.size() - 1` when `v` is empty: `size()` is unsigned, so this wraps around to a huge number.
- Choosing `std::list` for performance without measuring.
- Comparators that are not a **strict weak ordering** (`<=` instead of `<`): undefined behavior in `sort` and in `map`.

## Further reading

- cppreference: *Containers library*, *Algorithms library*, *Iterator invalidation* (in each container's page)
- Bjarne Stroustrup, *A Tour of C++*, chapters on containers and algorithms
- Sean Parent, *C++ Seasoning* (talk): "no raw loops"
