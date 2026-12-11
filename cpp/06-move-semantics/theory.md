# 06 · Move semantics

## Goals

- Understand **value categories** (lvalues and rvalues) and rvalue references (`T&&`).
- Know what `std::move` really does (nothing, at run time) and when a move happens.
- Write move constructors and move assignment, and understand why they must be `noexcept`.
- Use copy elision, pass-by-value, `emplace_back` and perfect forwarding (`std::forward`) to avoid copies.

## The problem

Before C++11, returning or inserting a large object copied it, even when the source was about to be destroyed anyway:

```cpp
std::vector<std::string> lines = read_lines(file);   // the vector inside read_lines is about to die
names.push_back(first + " " + last);                 // the temporary string is about to die
```

Copying a `std::string` allocates and copies its characters. **Moving** it steals the pointer to the buffer and leaves the source empty: three word-sized assignments, whatever the length.

## Value categories

Every expression is either:

- an **lvalue**: it names an object that outlives the expression and has an address: `x`, `v[0]`, `*p`, `obj.member`;
- an **rvalue**: a temporary or a value about to expire: `42`, `a + b`, `std::string("hi")`, `f()` when `f` returns by value, `std::move(x)`.

Overload resolution can tell them apart through reference types:

```cpp
void push_back(const T &value);   // binds to anything; used for lvalues: copy
void push_back(T &&value);        // binds only to rvalues; preferred for them: move
```

## `std::move` is a cast

```cpp
template <typename T>
std::remove_reference_t<T> &&move(T &&t) noexcept { return static_cast<std::remove_reference_t<T> &&>(t); }
```

`std::move(x)` **moves nothing**. It turns the lvalue `x` into an rvalue, so that the move overload is chosen. The move constructor called next does the stealing. Two consequences:

- After `T y = std::move(x);`, `x` is in a **valid but unspecified** state. You may assign to it or destroy it. Do not read it unless the type promises something (moved-from `std::string`, `std::vector` and `std::unique_ptr` are empty in practice).
- `std::move` on a **`const`** object yields `const T&&`, which cannot bind to `T&&`. The **copy** constructor is chosen, silently. The solution's `movelab` shows `std::move of a const object: copies 1`.

## Writing move operations

For a class that manages a resource (see the rule of five in exercise 05):

```cpp
Vec(Vec &&other) noexcept
    : data_(std::exchange(other.data_, nullptr)),
      size_(std::exchange(other.size_, 0)),
      capacity_(std::exchange(other.capacity_, 0)) {}
```

For a class made of well-behaved members, the generated moves are correct: **write nothing** (rule of zero).

Inside the move constructor, `other` has a name, so it is an **lvalue**. To move one of its members, write `std::move(other.name_)`. A named rvalue reference is an lvalue: the most common surprise in this topic.

## Why `noexcept` matters

When `std::vector` grows, it allocates new storage and transfers its elements. If moving an element throws halfway, some elements are in the new storage and some in the old, and the vector cannot be restored: the **strong exception guarantee** of `push_back` would break. So the vector uses `std::move_if_noexcept`: it moves elements whose move constructor is `noexcept`, and **copies** the others.

The solution's `movelab` measures it, for 8 `emplace_back` calls (reallocations at sizes 1, 2 and 4, so 1+2+4 = 7 elements relocated):

```
std::vector grows to 8, noexcept move                copies   0  moves   7
std::vector grows to 8, move may throw               copies   7  moves   0
Vec grows to 8, noexcept move                        copies   0  moves   7
Vec grows to 8, move may throw                       copies   7  moves   0
```

Forget `noexcept` on a move constructor, and every reallocation copies. Generated moves are `noexcept` when the members' moves are.

## Copy elision

Some copies and moves never happen at all:

```cpp
Tracked make_temporary() { return Tracked("temp"); }   // C++17: guaranteed, no copy and no move
Tracked make_named() { Tracked t("named"); return t; } // NRVO: allowed, done by GCC and Clang even at -O0
```

```
return a temporary (guaranteed elision)              copies   0  moves   0
return a named local (NRVO)                          copies   0  moves   0
```

If NRVO cannot apply (for example, two different named objects returned on different paths), `return t;` still **moves**: a returned local is treated as an rvalue. So never write `return std::move(t);`. It prevents NRVO, and `-Wpessimizing-move` warns about it.

## Passing arguments

```
pass by const&                                       copies   0  moves   0
pass an lvalue by value                              copies   1  moves   0
pass std::move(x) by value                           copies   0  moves   1
pass a temporary by value                            copies   0  moves   0
```

Guidelines:
- Read-only access: `const T&` (or `std::string_view`, `std::span`).
- A function that **keeps** a copy (a constructor storing a member, a setter): take it **by value** and `std::move` it into place. Callers with a temporary pay one move; callers with an lvalue pay the copy they needed anyway.

```cpp
class Person {
public:
    explicit Person(std::string name) : name_(std::move(name)) {}
private:
    std::string name_;
};
```

## `emplace_back` and perfect forwarding

```
vector::push_back(lvalue)                            copies   1  moves   0
vector::push_back(std::move(lvalue))                 copies   0  moves   1
vector::push_back(temporary)                         copies   0  moves   1
vector::emplace_back(args)                           copies   0  moves   0
```

`emplace_back` takes the **constructor arguments** and builds the element directly in the vector's storage:

```cpp
template <typename... Args>
T &emplace_back(Args &&...args) {
    ...
    std::construct_at(data_ + size_, std::forward<Args>(args)...);
}
```

In a template, `Args&&` is a **forwarding reference**: it binds to lvalues (deducing `Args` as `X&`) and to rvalues (deducing `X`). `std::forward<Args>(arg)` passes each argument on with its **original** category: lvalues stay lvalues (copied), rvalues stay rvalues (moved). Use `std::forward` on forwarding references, and `std::move` on rvalue references.

## Implementing a vector: what the solution shows

`movelab::Vec<T>` separates **allocation** from **construction**:

- `::operator new(n * sizeof(T), std::align_val_t{alignof(T)})` gets raw memory, without constructing anything;
- `std::construct_at(p, args...)` (placement new) constructs an element in it;
- `std::destroy_at(p)` / `std::destroy_n(p, n)` runs destructors, without freeing anything.

Two subtle points, both covered by the tests:

1. `v.push_back(v[0])` when the vector is full: the argument refers into the storage about to be released. The new element must be constructed in the new storage **before** the old elements are moved away.
2. If copying during reallocation throws, the partially filled new storage is cleaned up and the vector is left **unchanged**. The test forces a copy to fail with a "copy budget", then checks the size, the contents, and that no object leaked.

## Debugging tips

- An instrumented type like `Tracked` is the quickest way to find unexpected copies. Alternatively, `= delete` the copy constructor temporarily: the compiler errors show every place that copies.
- `-Wpessimizing-move` and `-Wredundant-move` (GCC and Clang) flag `std::move` that hurts or does nothing.
- clang-tidy: `performance-move-const-arg`, `performance-unnecessary-value-param`, `bugprone-use-after-move`.
- In gdb/lldb, `break movelab::BasicTracked<true>::BasicTracked(movelab::BasicTracked<true>&&)` stops at every move, and `bt` shows who moved.

## Common pitfalls

- Using an object after `std::move`ing from it (`bugprone-use-after-move` finds this).
- `std::move` on a `const` object, or returning `std::move(local)`.
- A move constructor without `noexcept`.
- Declaring a destructor (even `= default`) suppresses the generated moves: the class silently copies instead. Follow the rule of zero, or declare all five.
- Expecting `std::move` to be expensive or cheap by itself: it is a cast; the cost is in the constructor it selects.

## Further reading

- cppreference: *Value categories*, *Move constructors*, *Copy elision*, `std::move_if_noexcept`
- Scott Meyers, *Effective Modern C++*, chapter 5 (rvalue references, move semantics and perfect forwarding)
- Howard Hinnant, *Everything you ever wanted to know about move semantics* (talk)
