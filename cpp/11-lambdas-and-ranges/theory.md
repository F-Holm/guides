# 11 · Lambdas and ranges

## Goals

- Write lambdas, and choose their captures deliberately.
- Use generic, stateful and recursive lambdas, and know when `std::function` is needed.
- Build lazy data pipelines with `std::views` and `std::ranges` algorithms, including the C++23 additions.
- Avoid the lifetime traps of both.

## Lambdas

A lambda expression creates an object of an unnamed class with an `operator()`:

```cpp
auto add = [](int a, int b) { return a + b; };    // roughly: struct __lambda { int operator()(int a, int b) const {...} };
add(2, 3);                                        // 5
std::ranges::sort(people, [](const Person &a, const Person &b) { return a.age < b.age; });
```

### Captures

| Capture | Meaning |
|---------|---------|
| `[]` | nothing |
| `[x]`, `[=]` | copy `x` (or every variable used) **when the lambda is created** |
| `[&x]`, `[&]` | refer to `x` (or every variable used): sees later changes, and must not outlive it |
| `[this]` / `[*this]` | the current object, by pointer / by copy |
| `[n = start]`, `[p = std::move(ptr)]` | **init capture**: a new member, initialized by any expression (moves a `unique_ptr` in) |

```cpp
int x = 1;
auto by_value = [x] { return x; };
auto by_ref = [&x] { return x; };
x = 2;
by_value();   // 1
by_ref();     // 2
```

Prefer explicit captures to `[=]`/`[&]` in code that outlives the current statement. A lambda that captures **by reference** and is stored, returned or passed to another thread dangles once the variables go away. `[=]` in a member function captures `this` (a pointer), not the members, which is just as dangerous; C++20 deprecated this implicit capture of `this`.

### `mutable` and state

`operator()` is `const` by default, so copied captures cannot be modified. `mutable` lifts that:

```cpp
auto make_counter(int start) {
    return [n = start]() mutable { return n++; };
}
auto c1 = make_counter(5);
auto c2 = c1;          // copies the state
c1(); c1(); c2();      // 5, 6, 5
```

### Generic lambdas

`auto` parameters make `operator()` a template:

```cpp
auto print = [](const auto &x) { std::println("{}", x); };
auto sum = [](auto... xs) { return (xs + ...); };
auto typed = []<typename T>(const std::vector<T> &v) { return T{}; };   // explicit template parameters
```

### Recursion: deducing this

A lambda has no name inside its own body. C++23's **explicit object parameter** gives it one:

```cpp
constexpr auto fib = [](this auto const &self, int n) -> std::uint64_t {
    return n < 2 ? n : self(n - 1) + self(n - 2);
};
static_assert(fib(10) == 55);
```

The solution's variadic `compose(f, g, h)` recurses the same way. Writing `inner = compose(rest...)` in its own initializer fails with GCC's `use of 'flow::compose' before deduction of 'auto'`.

### `std::function` vs templates

Every lambda has its **own type**. To accept "any callable":

- **A template parameter** (`template <typename F> void each(F f)`, or `std::invocable<int> auto f`): no overhead, and the call can be inlined. Use this by default.
- **`std::function<R(Args...)>`**: one type for every callable with that signature (type erasure). Needed to store callables of different types in one container or member, as the solution's `Memoized` and the `Signal` of exercise 09 do. The cost: a possible heap allocation, and an indirect call that cannot be inlined. C++23 adds `std::move_only_function`, which can hold move-only lambdas.

## Ranges and views

C++20 algorithms take whole ranges, and accept **projections**:

```cpp
std::ranges::sort(sales, {}, &Sale::region);                      // compare by region
auto it = std::ranges::find(sales, "north", &Sale::region);
auto total = std::ranges::fold_left(values, 0.0, std::plus<>{});  // C++23
```

A **view** is a lazy, cheap-to-copy range adaptor. It computes elements on demand, as you iterate. Views compose with `|`:

```cpp
auto lines = csv | std::views::split('\n')
                 | std::views::transform([](auto &&l) { return std::string_view(l.begin(), l.end()); })
                 | std::views::drop(1)                                   // the header
                 | std::views::filter([](std::string_view l) { return !l.empty(); });
for (std::string_view l : lines) { ... }       // nothing runs until here
auto v = lines | std::ranges::to<std::vector>();   // C++23: materialize into a container
```

| View | Produces |
|------|----------|
| `filter(pred)`, `transform(f)` | the elements satisfying `pred`; `f(x)` for each |
| `take(n)`, `drop(n)`, `take_while`, `drop_while` | a prefix or a suffix |
| `split(delim)`, `join`, `join_with(sep)` (C++23) | pieces, and flattening |
| `keys`, `values`, `elements<N>` | members of pairs and tuples |
| `iota(a, b)`, `repeat(x, n)` (C++23) | generated sequences |
| `reverse`, `common`, `as_const` (C++23) | adapted iteration |
| `enumerate` (C++23) | `(index, element)` pairs |
| `zip(a, b)`, `zip_transform(f, a, b)` (C++23) | elements of several ranges in lockstep |
| `pairwise_transform(f)`, `adjacent<N>` (C++23) | neighbours: `f(x[i], x[i+1])` |
| `chunk(n)`, `chunk_by(pred)`, `slide(n)`, `stride(n)` (C++23) | groups and windows |
| `cartesian_product(a, b)` (C++23) | every combination |

The solution's `totals_by` groups with `chunk_by` after sorting, and folds each group:

```cpp
std::ranges::sort(sales, {}, key);
return sales | std::views::chunk_by([&](const Sale &a, const Sale &b) { return std::invoke(key, a) == std::invoke(key, b); })
             | std::views::transform([&](auto &&group) {
                   double sum = std::ranges::fold_left(group | std::views::transform(&Sale::total), 0.0, std::plus<>{});
                   return std::pair{std::string(std::invoke(key, *group.begin())), sum};
               })
             | std::ranges::to<std::vector>();
```

`std::invoke(key, sale)` calls `key` whether it is a lambda or a pointer to member (`&Sale::region`).

## Lifetimes and other traps

- **Views do not own** the data they refer to (except `owning_view`, which is created when you pipe an rvalue container). A view returned from a function, over a local container, dangles.
- An algorithm called on a temporary returns `std::ranges::dangling` instead of an iterator, so `*std::ranges::find(make_vector(), 2)` does not compile: `no match for 'operator*' (operand type is 'std::ranges::dangling')`.
- **`filter_view` cannot be iterated through `const`**. It caches its first element on the first `begin()`, so `begin()` is not `const`. A function taking `const auto &r` cannot loop over a filter view: GCC reports `passing 'const std::ranges::filter_view<...>' as 'this' argument discards qualifiers`, and Clang reports `function is not marked const`. Take views by value or as `auto &&`.
- Do not modify elements through a `filter_view` so that they no longer satisfy the predicate.
- A **stateful** lambda (with `mutable`) inside a view runs once per element access. That is correct only if the view is traversed exactly once, in order (as `running_totals` does with `ranges::to`).
- Laziness re-evaluates: `transform` is called again each time an element is read. Materialize with `ranges::to` when a pipeline is read more than once.

## Debugging tips

- Lambdas appear in backtraces with compiler-generated names: `main::{lambda(int)#1}::operator()(int) const` (GCC) or `main()::$_0::operator()(int) const` (Clang). gdb: `break 'main::{lambda(int)#1}::operator()'` is awkward; break on the file and line instead (`break sales.cpp:42`).
- `info locals` / `frame variable` inside a lambda show its captures as members (`__x`, or the variable's own name).
- Range errors are long. Look for the **first** "constraints not satisfied" note: it usually names the concept the range failed (`viewable_range`, `input_range`, `const-iterable`...).
- Step through a pipeline with a temporary `| std::views::transform([](auto x) { std::println("{}", x); return x; })` stage.

## Common pitfalls

- Capturing by reference in a callback that runs later (a thread, an event loop, a stored `std::function`).
- `[=]` in a member function captures `this`, not the members.
- Returning a view over a local container or a temporary string.
- `std::function` in hot loops where a template would do.
- Iterating a view twice and expecting it to be cheap, or a stateful lambda to run once.

## Further reading

- cppreference: *Lambda expressions*, *Ranges library*, *Explicit object parameter*
- Tristan Brindle, *An Overview of Standard Ranges* (CppCon 2019 talk)
- Barry Revzin, *Deducing this* proposal (P0847) and blog posts on views and const-iteration
