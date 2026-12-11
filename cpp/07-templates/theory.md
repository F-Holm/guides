# 07 · Templates and concepts

## Goals

- Write function and class templates, including non-type parameters.
- Constrain templates with **concepts** and `requires`, so that misuse gives short, readable errors.
- Use variadic templates and fold expressions, `if constexpr`, and class template argument deduction (CTAD).
- Run code at compile time with `constexpr`/`consteval`, and test it with `static_assert`.

## Function templates

```cpp
template <typename T>
T largest(T a, T b) { return a < b ? b : a; }

largest(3, 7);           // T deduced as int
largest(2.5, 1.0);       // T = double
largest<double>(3, 7.5); // explicit: deduction would conflict (int vs double)
```

A template is not code; it is a recipe. The compiler **instantiates** a separate function for each set of template arguments used, at compile time. Consequences:

- Templates live in **headers**: the compiler needs the full definition at every point of use.
- Each instantiation is fully optimized for its types; there is no run-time dispatch.
- Errors inside a template show up at instantiation, deep inside the implementation, unless the template is **constrained**.

## Class templates and non-type parameters

```cpp
template <typename T, std::size_t N>
    requires(N > 0)
class RingBuffer {
    std::array<T, N> data_{};
    ...
};

RingBuffer<double, 5> window;   // N is a compile-time constant: no heap allocation
```

Non-type template parameters can be integers, enums, pointers, and (since C++20) floating-point values and simple class types. `RingBuffer<double, 3>` and `RingBuffer<double, 5>` are **different types**.

The solution's `movavg` chooses the window at run time, so it dispatches to one of three instantiations:

```cpp
if (w == "3") return run<3>();
if (w == "5") return run<5>();
if (w == "10") return run<10>();
```

## Concepts

A **concept** is a named compile-time predicate on types:

```cpp
template <typename T>
concept Number = (std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>;

template <typename R>
concept NumberRange = std::ranges::input_range<R> && Number<std::ranges::range_value_t<R>>;
```

The standard library defines many in `<concepts>`, `<iterator>` and `<ranges>`: `std::integral`, `std::same_as`, `std::convertible_to`, `std::totally_ordered`, `std::invocable<F, Args...>`, `std::ranges::input_range`, and others.

Four equivalent ways to apply one:

```cpp
template <NumberRange R> double mean(const R &values);                 // type-constraint
template <typename R> requires NumberRange<R> double mean(const R &v); // requires-clause
template <typename R> double mean(const R &v) requires NumberRange<R>; // trailing requires-clause
double mean(const NumberRange auto &values);                           // abbreviated template
```

### The point: errors

Without a constraint, `mean(std::vector<std::string>{...})` fails inside the function body, on the line that converts an element to `double`, after a cascade of "required from" lines. With the constraint, the call is rejected **at the call site**, and Clang explains why:

```
error: no matching function for call to 'mean'
note: candidate template ignored: constraints not satisfied [with values:auto = std::vector<std::string>]
note: because 'std::vector<std::basic_string<char>>' does not satisfy 'NumberRange'
note: because '...' (aka 'std::basic_string<char>') does not satisfy 'Number'
note: because 'std::basic_string<char>' does not satisfy 'integral'
```

GCC prints `no operand of the disjunction is satisfied`, and suggests `-fconcepts-diagnostics-depth=2` for more detail.

Constraints also select **overloads**: when several constrained templates match, the most constrained wins (`std::integral` beats a plain `typename`).

### Requires-expressions

```cpp
template <typename T>
concept Printable = requires(std::ostream &os, const T &x) {
    os << x;                                    // this expression must compile
    { x.size() } -> std::convertible_to<std::size_t>;  // ...and have a usable type
    typename T::value_type;                     // this type must exist
};
```

A requires-expression evaluates to `true` if its body would compile. **Inside a template** (a concept, a constrained function) an invalid expression makes it `false`. **Outside** one, an invalid expression is a hard error. GCC rejects `static_assert(!requires { mean(std::vector<std::string>{}); });`. The solution's tests wrap such checks in small concepts:

```cpp
template <typename R>
concept HasMean = requires(const R &r) { mean(r); };
static_assert(!HasMean<std::vector<std::string>>);
```

## Variadic templates and fold expressions

```cpp
template <Number... Ts>                // a parameter pack: zero or more types
    requires(sizeof...(Ts) > 0)
constexpr std::common_type_t<Ts...> sum(Ts... values) {
    return (values + ...);             // a fold: v1 + (v2 + (v3 + ...))
}

sum(1, 2, 3);     // int 6
sum(1, 2.5);      // double 3.5
```

Folds work with any binary operator. The comma operator runs an expression once per element:

```cpp
(push(static_cast<T>(values)), ...);   // push each value, in order
(append(values), ...);                 // used by join(", ", 1, "two", 3.5)
```

`Ts... values` takes copies; `const Ts &...values` takes references; `Ts &&...values` with `std::forward<Ts>(values)...` forwards them (exercise 06).

## `if constexpr`

```cpp
template <typename T>
std::string describe(const T &value) {
    if constexpr (std::integral<T>) return std::format("integer {}", value);
    else if constexpr (std::ranges::range<T>) return std::format("range of {} elements", std::ranges::distance(value));
    else return "something else";
}
```

The condition is evaluated at compile time, and the discarded branches are **not instantiated**. That is why `std::ranges::distance(value)` does not break `describe(42)`. With a plain `if`, both branches must compile for every `T`.

## Class template argument deduction

```cpp
std::vector v{1, 2, 3};               // std::vector<int>
std::pair p{1, 2.5};                  // std::pair<int, double>
RingBuffer rb{10, 20, 30};            // RingBuffer<int, 3>, through a deduction guide:

template <typename T, typename... U>
RingBuffer(T, U...) -> RingBuffer<T, 1 + sizeof...(U)>;
```

The compiler deduces class template arguments from the constructor arguments. A **deduction guide** says how, when the constructor alone cannot (here, `N` does not appear in any constructor parameter type).

## Compile-time code: `constexpr` and `consteval`

- `constexpr` functions and constructors **can** run at compile time, when called in a constant expression (`static_assert`, an array size, a template argument, a `constexpr` variable), and otherwise run at run time.
- `consteval` functions **must** run at compile time.
- Since C++20, `std::array`, `std::optional`, `std::string` and `std::vector` (transiently), and even `try`/`catch` work in constant expressions. Undefined behavior is **not allowed** there: the compiler rejects it. That makes `static_assert` a free test that also checks for UB.

```cpp
consteval bool ring_buffer_wraps() {
    RingBuffer<int, 3> rb;
    for (int i = 1; i <= 5; ++i) rb.push(i);
    return rb.front() == 3 && rb.back() == 5;
}
static_assert(ring_buffer_wraps());   // if the file compiles, the test passed
```

Calling `pop()` on an empty buffer in a constant expression reaches a `throw`, which is not a constant expression: a compile error.

## Iterators for your own containers

A range-for or an `std::ranges` algorithm only needs `begin()` and `end()`, returning a type that models an iterator concept. The solution's `RingBuffer::iterator` has `value_type`, `difference_type`, `operator*`, both `operator++`, and a defaulted `operator==`. That is enough for `std::forward_iterator`, which is checked with `static_assert(std::forward_iterator<iterator>)`.

## Debugging tips

- **Read template errors from the top.** The first error and its "required from here" line (your code) matter; the rest is the path through the library. Clang's errors are often shorter.
- Find out what a type is: `static_assert(std::is_same_v<decltype(x), void>);` fails and prints the real type. `TypeDisplayer<decltype(x)> td;` (an undefined template) does the same.
- `-ftemplate-backtrace-limit=0` shows the full instantiation chain (it is cut at 10 by default); `-fconcepts-diagnostics-depth=N` (GCC) explains concept failures in more depth.
- Debuggers show instantiations by their full names: `break tmpl::RingBuffer<double, 3ul>::push` (gdb) and `breakpoint set -r 'RingBuffer<.*>::push'` (lldb, by regex, for every instantiation). `info functions push` (gdb) and `image lookup -r -n push` (lldb) list them.
- https://cppinsights.io shows the code the compiler generates from a template, a lambda or a range-for.

## Common pitfalls

- Defining a template in a `.cpp` file: "undefined reference" at link time, for every instantiation other files use.
- Dependent names: inside a template, `T::value_type x;` needs `typename T::value_type x;`, and `obj.template get<0>()` needs `template` when `obj` depends on `T`.
- Over-constraining (requiring more than the code uses), or under-constraining (`typename` everywhere, with errors deep inside).
- Code bloat: each instantiation is a separate copy of the code. Move non-dependent code into ordinary functions.
- A `requires { ... }` check on invalid code outside a template: a hard error, not `false`.

## Further reading

- cppreference: *Templates*, *Constraints and concepts*, *Fold expressions*, *Class template argument deduction*, `constexpr`
- C++ Core Guidelines, section *T: Templates and generic programming*
- Nicolai Josuttis, *C++20 – The Complete Guide* (concepts chapters)
