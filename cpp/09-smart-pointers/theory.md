# 09 · Smart pointers

## Goals

- Express **ownership** in types: `std::unique_ptr` (one owner), `std::shared_ptr` (shared), `std::weak_ptr` (a non-owning observer) and plain pointers and references (a non-owning borrow).
- Never write `new` and `delete` in application code.
- Recognize and break reference cycles.
- Wrap C resources with custom deleters.

## Who owns this?

Every heap object needs exactly one answer to "who deletes it, and when?". Smart pointers put the answer in the type:

| Type | Meaning | Cost |
|------|---------|------|
| `std::unique_ptr<T>` | I am the only owner; it dies with me (or when I hand it over) | the size of a raw pointer, no overhead |
| `std::shared_ptr<T>` | we all own it; the last owner deletes it | two pointers, plus an atomic reference count in a control block |
| `std::weak_ptr<T>` | I can see it, if it still exists; I do not keep it alive | like `shared_ptr` |
| `T*` / `T&` | I am borrowing it; someone else guarantees it outlives me | nothing |

The default is `unique_ptr`. Reach for `shared_ptr` only when ownership is truly shared, with no single natural owner. Plain pointers are fine as long as they **do not own**: they mean "optional non-owning reference".

## `std::unique_ptr`

```cpp
auto p = std::make_unique<Widget>(arg1, arg2);  // allocates and constructs
p->draw();
std::unique_ptr<Widget> q = std::move(p);        // ownership moves; p is now null
// std::unique_ptr<Widget> r = q;                // error: copy constructor is deleted
Widget *raw = q.get();                           // borrow, without taking ownership
q.reset();                                       // deletes now
```

- `std::make_unique` avoids writing `new`, and is exception-safe.
- Returning a `unique_ptr` from a factory, or taking one by value, documents a transfer of ownership: `std::unique_ptr<Node> detach(std::string_view name);`.
- Containers of `unique_ptr` own their elements: `std::vector<std::unique_ptr<Shape>>` is the usual way to hold polymorphic objects. The base class needs a **virtual destructor** (exercise 02).
- `std::unique_ptr<T[]>` holds arrays, but `std::vector<T>` is almost always better.

### Ownership trees

The solution's `Node` owns its children with `std::vector<std::unique_ptr<Node>>`, and points to its parent with a plain `Node*`. A child never outlives its parent, so the back pointer can never dangle, and nothing needs to be counted. Destroying the root destroys the whole tree, recursively. (For very deep trees, that recursion can overflow the stack; a production tree would destroy iteratively.)

## `std::shared_ptr`

```cpp
auto a = std::make_shared<std::string>("shared");   // one allocation: object + control block
auto b = a;                                          // count 2
a.use_count();                                       // 2 (for debugging; racy under threads)
```

The solution's `smartdemo` traces the count:

```
after make_shared:   use_count 1
with b and v[0..1]:  use_count 4
b and v gone, +weak: use_count 1, expired false
after a.reset():     expired true, lock() empty
```

- **Copying** a `shared_ptr` increments an atomic counter. Pass `const std::shared_ptr<T>&`, or better a `T&`, when the callee does not need to share ownership.
- Use `make_shared`: one allocation instead of two, and no leak if an argument expression throws.
- The count is thread-safe; the **object** is not. Two threads modifying `*p` still need a mutex.
- `std::shared_ptr<T>(this)` creates a **second** control block: double delete. Inherit from `std::enable_shared_from_this<T>`, and call `shared_from_this()`, to get a `shared_ptr` that shares the existing one.

## `std::weak_ptr` and cycles

A reference count cannot free a cycle:

```cpp
struct LeakyPerson { std::shared_ptr<LeakyPerson> partner; };
auto romeo = std::make_shared<LeakyPerson>();
auto juliet = std::make_shared<LeakyPerson>();
romeo->partner = juliet;
juliet->partner = romeo;
// at scope exit: each count drops from 2 to 1, never to 0: both leak
```

```
shared_ptr partners, out of scope: 2 people alive (leaked)
```

Make one direction (or both) a `std::weak_ptr`. A weak pointer does not count toward ownership. To use it, `lock()` it: you get a `shared_ptr` that keeps the object alive while you use it, or an empty one if it is already gone:

```cpp
if (std::shared_ptr<Person> p = romeo->partner.lock()) {
    std::println("{}", p->name);
}
```

Other uses of `weak_ptr`:
- **caches** that must not keep values alive (`Cache<K, V>` in the solution);
- **observers**: the solution's `Signal` stores `weak_ptr`s, and a subscription ends when its token is destroyed;
- **parent links** in shared graphs.

## Custom deleters

`unique_ptr` can manage any resource:

```cpp
using FilePtr = std::unique_ptr<std::FILE, decltype([](std::FILE *f) { std::fclose(f); })>;
static_assert(sizeof(FilePtr) == sizeof(std::FILE *));      // a stateless deleter costs nothing

struct FreeDeleter { void operator()(void *p) const noexcept { std::free(p); } };
std::unique_ptr<char, FreeDeleter> copy(::strdup("text"));   // malloc'd memory goes back to free
```

The lambda in `decltype(...)` is allowed since C++20 (a lambda in an unevaluated context). With `shared_ptr`, the deleter is a constructor argument, and not part of the type: `std::shared_ptr<FILE>(f, &std::fclose)`.

For resources with more than a pointer (a file descriptor `int`, a handle plus a size), write a class instead, as in exercise 05.

## Parameters: what to take

| Signature | Meaning |
|-----------|---------|
| `void f(Widget&)` / `const Widget&` | uses the object; does not care how it is owned. The default. |
| `void f(Widget*)` | the same, but it may be null |
| `void f(std::unique_ptr<Widget>)` | takes ownership (the caller must `std::move`) |
| `void f(std::unique_ptr<Widget>&)` | may reseat the caller's pointer (rare) |
| `void f(std::shared_ptr<Widget>)` | shares ownership: will keep a copy |
| `void f(const std::shared_ptr<Widget>&)` | might keep a copy (rare) |

## Debugging tips

- LeakSanitizer (`make asan`) reports cycles. Objects only reachable from each other appear as **indirect** leaks, with the allocation stack:

  ```
  ==12708==ERROR: LeakSanitizer: detected memory leaks
  Indirect leak of 64 byte(s) in 1 object(s) allocated from:
      #9 0x58eb59675582 in main src/smartdemo.cpp:42
  SUMMARY: AddressSanitizer: 128 byte(s) leaked in 2 allocation(s).
  ```

  If the report hangs before printing, the symbolizer is waiting for debuginfod servers: run with `DEBUGINFOD_URLS=` (empty).
- gdb and lldb pretty-print smart pointers. In gdb, `print a` shows `std::shared_ptr<std::__cxx11::basic_string<char, ...>> (use count 2, weak count 1) = {get() = 0x55555556f030}`; `print *a` dereferences.
- To find out who keeps an object alive, set a breakpoint in its destructor, and see whether it is ever reached. Or set a watchpoint on the count in the control block: `watch -l p._M_refcount._M_pi->_M_use_count` (libstdc++).
- A dangling `get()` result, or a use after `reset()`, shows up in ASan as `heap-use-after-free`.

## Common pitfalls

- Two smart pointers created from the same raw pointer: a double delete.
- `shared_ptr` everywhere "to be safe": the ownership becomes unclear, cycles appear, and the atomic increments cost time.
- Storing `this` in a `shared_ptr` without `enable_shared_from_this`; calling `shared_from_this()` in the constructor, or on an object not owned by a `shared_ptr` (it throws `std::bad_weak_ptr`).
- `delete` on memory from `malloc`, or `free` on memory from `new`: use the matching deleter.
- Holding the `shared_ptr` from `weak.lock()` longer than needed, which defeats the cache.

## Further reading

- C++ Core Guidelines, section *R: Resource management* (R.20–R.37 on smart pointers)
- cppreference: `std::unique_ptr`, `std::shared_ptr`, `std::weak_ptr`, `std::enable_shared_from_this`
- Herb Sutter, *GotW #91: Smart Pointer Parameters*
