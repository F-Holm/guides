# 05 · Classes and RAII

## Goals

- Write classes that keep their **invariants**: constructors establish them, member functions preserve them.
- Tie every resource (memory, file descriptor, mapping, lock, directory) to an object's lifetime: **RAII**.
- Know the special member functions, and apply the **rule of zero** and the **rule of five**.
- Write move-only handle types, and use copy-and-swap.

## Classes in one page

```cpp
class Temperature {
public:
    explicit Temperature(double kelvin) : kelvin_(kelvin) {   // member initializer list
        if (kelvin < 0) throw std::invalid_argument("below absolute zero");
    }
    double celsius() const { return kelvin_ - 273.15; }        // const: does not modify the object
    static Temperature freezing() { return Temperature(273.15); }

private:
    double kelvin_;                                            // invariant: kelvin_ >= 0
};
```

- `struct` and `class` differ only in the default access (`public` vs `private`). By convention, `struct` is for plain data and `class` is for types with invariants.
- Members are initialized in **declaration order**, whatever order the initializer list uses. `-Wall` warns when the two differ.
- Mark one-argument constructors `explicit`, or `Temperature t = 300.0;` and `f(300.0)` silently convert a `double`.
- `const` member functions can be called on `const` objects and references. Make every function that does not modify the object `const`.
- Default member initializers (`int fd_ = -1;`) give every constructor the same starting point.

## Lifetime: constructors and destructors

An object's destructor runs **automatically and deterministically**:
- when a local variable goes out of scope, in reverse order of construction;
- during **stack unwinding**, when an exception passes through;
- when its owner (another object, a container, a `unique_ptr`) is destroyed.

That is the foundation of RAII.

## RAII: Resource Acquisition Is Initialization

Acquire the resource in a constructor; release it in the destructor. Then a resource cannot leak, whatever path the code takes: early `return`, `break`, or an exception.

```cpp
void copy_header(const char *path) {
    raii::UniqueFd fd = raii::UniqueFd::open(path, O_RDONLY);   // throws if it fails
    if (!looks_valid(fd.get())) return;                         // closed here
    process(fd.get());                                          // may throw: closed during unwinding
}                                                               // closed here
```

Compare with C, where every exit path must remember the cleanup (`goto cleanup` in [C exercise 14](../../c/14-error-handling/theory.md)). The standard library is RAII throughout:
- `std::vector` and `std::string` own memory;
- `std::fstream` owns a file;
- `std::lock_guard` holds a mutex;
- `std::unique_ptr` owns a heap object;
- `std::jthread` joins its thread.

### When a constructor throws

If a constructor throws, the object never existed: **its destructor does not run**. The members and bases already constructed **are** destroyed, and so are the constructor's local variables. So build classes from RAII pieces, and a failure halfway through cleans up after itself:

```cpp
MappedFile::MappedFile(const std::filesystem::path &path) {
    UniqueFd fd = UniqueFd::open(path, O_RDONLY);
    struct stat st{};
    if (::fstat(fd.get(), &st) != 0)
        throw std::system_error(errno, std::generic_category(), path.string());  // fd closes itself
    ...
}
```

The solution's tests count the entries of `/dev/fd` before and after failed constructions, to prove nothing leaks.

### Destructors must not throw

Destructors are `noexcept` by default. A destructor that throws during stack unwinding calls `std::terminate`. But `close()` can fail (for example, with a delayed write error on NFS), so:
- the destructor ignores the error, as a best effort;
- the class may offer an explicit `close()` that reports it, for callers who care (`std::fstream::close()` sets `failbit`).

## The special member functions

| Function | Signature | Generated when |
|----------|-----------|----------------|
| default constructor | `T()` | no other constructor is declared |
| destructor | `~T()` | always (unless declared) |
| copy constructor | `T(const T&)` | no move operation is declared |
| copy assignment | `T& operator=(const T&)` | no move operation is declared |
| move constructor | `T(T&&)` | no copy operation, move operation or destructor is declared |
| move assignment | `T& operator=(T&&)` | same as the move constructor |

The generated versions copy or move **each member**. That is right for members that manage themselves (`std::string`, `std::vector`, `UniqueFd`), and wrong for a raw pointer or a raw descriptor: two objects would free the same resource.

`= default` asks for the generated version explicitly; `= delete` forbids the operation.

### Rule of zero

> A class that does not manage a resource directly should declare **none** of the five.

```cpp
struct Document {                // copies (if possible), moves and destroys correctly, for free
    std::string title;
    std::vector<std::string> lines;
    raii::UniqueFd fd;           // a move-only member makes Document move-only too
};
```

### Rule of five

> A class that manages a resource directly must declare **all** of them, or delete the copies.

`raii::Buffer` owns a `new[]` array, so it defines the destructor, a deep copy constructor, a stealing move constructor, and assignment. In real code it would hold a `std::vector<char>`, and need none of them.

## Move-only handles

A file descriptor or a mapping cannot meaningfully be copied, but ownership can be **transferred**:

```cpp
class UniqueFd {
public:
    UniqueFd(const UniqueFd &) = delete;
    UniqueFd &operator=(const UniqueFd &) = delete;
    UniqueFd(UniqueFd &&other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    UniqueFd &operator=(UniqueFd &&other) noexcept {
        if (this != &other) reset(std::exchange(other.fd_, -1));
        return *this;
    }
    ~UniqueFd() { reset(); }
    ...
private:
    int fd_ = -1;
};
```

- `std::exchange(x, new_value)` sets `x` and returns its old value. That makes stealing a one-liner.
- The moved-from object must stay **valid but empty**: its destructor still runs, so it must not close anything.
- Mark moves `noexcept`. When `std::vector` reallocates, it only moves its elements if their move constructor cannot throw; otherwise it copies them (exercise 06 measures this).

Exercise 06 explains move semantics themselves: `&&`, `std::move`, value categories.

## Copy-and-swap

One assignment operator, taking its argument **by value**:

```cpp
Buffer &Buffer::operator=(Buffer other) noexcept {   // a copy, or a moved-into value
    swap(*this, other);                              // give our old contents to `other`
    return *this;                                    // `other` destroys them
}
```

- One function implements both copy and move assignment: the caller's argument is copied or moved into `other`.
- Self-assignment is harmless: `other` is a separate copy.
- **Strong exception guarantee**: the only operation that can throw, the copy, happens before `*this` is touched.
- The cost: copy assignment always allocates, even when the existing buffer is big enough.

Clang warns about a literal `a = a;` (`-Wself-assign-overloaded`). Real self-assignment happens through aliases (`a = *p`, `v[i] = v[j]`), which is how the solution's test does it.

## `explicit operator bool`

```cpp
explicit operator bool() const noexcept { return fd_ >= 0; }
```

`explicit` makes the conversion apply only in **boolean contexts**: `if (fd)`, `!fd`, `fd && x`, `while (fd)`. `bool b = fd;`, `int n = fd + 1;`, or passing `fd` to a `bool` parameter do not compile. The solution's test macro hit exactly this (`cannot convert 'raii::UniqueFd' to 'bool'`), and needed `static_cast<bool>(expr)`.

## A generic scope guard

For one-off cleanups that do not deserve a class:

```cpp
auto guard = raii::ScopeExit([&] { std::filesystem::remove(tmp); });
write_output(tmp);
std::filesystem::rename(tmp, final_path);
guard.dismiss();                  // success: do not remove
```

The Library Fundamentals TS v3 has `std::experimental::scope_exit`, which works the same way.

## Debugging tips

```sh
# gdb                                         # lldb
break raii::UniqueFd::~UniqueFd               breakpoint set -n '~UniqueFd'
break raii::UniqueFd::reset                   breakpoint set -n reset
bt                                            bt          # who destroyed it, and why (unwinding?)
catch throw                                   breakpoint set -E c++   # stop where an exception is thrown
```

- `make asan` reports leaks (LeakSanitizer) and double frees or `new[]`/`delete` mismatches, with the stack traces of the allocation and the free.
- `ls -l /proc/<pid>/fd` lists a running process's open descriptors. A count that keeps growing is a leak.
- `strace -e trace=openat,close,mmap,munmap ./build/debug/wcmap FILE` (package `strace`) shows each acquisition and release as the kernel sees it.

## Common pitfalls

- A raw owning pointer or descriptor member with the generated copy operations: a double free or double close.
- Forgetting `noexcept` on moves: containers silently copy, or cannot use the type efficiently.
- Using an object after moving from it, as if it still held its value. It is only valid for assignment and destruction, unless the type documents more.
- Calling virtual functions from constructors and destructors: the derived part does not exist yet, or no longer exists.
- Two-phase initialization (`init()` after construction). Construct complete objects, or throw.
- A destructor that can throw.

## Further reading

- C++ Core Guidelines, sections *C: Classes* and *R: Resource management*: <https://isocpp.github.io/CppCoreGuidelines/>
- cppreference: *The rule of three/five/zero*, *RAII*, *Copy assignment*
- Scott Meyers, *Effective Modern C++*, items 14 (`noexcept`) and 17 (special member function generation)
