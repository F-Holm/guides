# 13 · Filesystem and I/O

## Goals

- Work with paths, directories and file metadata through `std::filesystem`.
- Choose between the throwing and the `std::error_code` overloads.
- Read and write text and binary files with streams, and check stream state correctly.
- Format output with `std::format`/`std::print`.

## Paths

```cpp
#include <filesystem>
namespace fs = std::filesystem;

fs::path p = "/home/ana/photos/2025/img1.jpg";
p.filename();        // "img1.jpg"
p.stem();            // "img1"
p.extension();       // ".jpg"
p.parent_path();     // "/home/ana/photos/2025"
p / "x";             // appends a component with the right separator
fs::path("a/./b/../c").lexically_normal();          // "a/c" (no filesystem access)
fs::path("/a/b/c").lexically_relative("/a");        // "b/c"
fs::weakly_canonical("photos/../photos/img1.jpg");  // absolute, symlinks resolved, for existing parts
```

A `fs::path` holds the native format: bytes on POSIX, wide characters on Windows. Use `p.string()` to print, and `p.generic_string()` for `/` separators everywhere.

## Directory walks and metadata

```cpp
for (const fs::directory_entry &e : fs::directory_iterator(dir)) { ... }       // one level
for (const auto &e : fs::recursive_directory_iterator(dir)) {                   // the whole tree
    if (e.is_regular_file()) std::println("{} {}", e.path().string(), e.file_size());
}
```

- `directory_entry` caches what the directory listing returned (on Linux, the file type), so `e.is_directory()` is often free, while `fs::is_directory(path)` makes a system call.
- `is_regular_file()` **follows** symlinks; `is_symlink()` does not. The solution skips symlinked files unless `-L`.
- `recursive_directory_iterator` does not enter symlinked directories unless you pass `directory_options::follow_directory_symlink`; then beware of loops.
- `directory_options::skip_permission_denied` silently skips directories it cannot open, instead of reporting an error.
- The iteration order is unspecified: sort if the output must be stable.

Other operations: `fs::exists`, `fs::file_size`, `fs::last_write_time`, `fs::status(p).permissions()`, `fs::create_directories`, `fs::copy` / `fs::copy_file`, `fs::rename`, `fs::remove`, `fs::remove_all`, `fs::permissions`, `fs::create_symlink`, `fs::temp_directory_path`, `fs::space`. The solution's test builds its whole fixture with them.

## Errors: exceptions or `error_code`

Each function has two overloads:

```cpp
auto n = fs::file_size(p);                   // throws fs::filesystem_error (with both paths and the errno)

std::error_code ec;
auto n = fs::file_size(p, ec);               // never throws; check ec
if (ec) std::println(stderr, "{}: {}", p.string(), ec.message());   // "x: No such file or directory"
if (ec == std::errc::permission_denied) ...                          // portable comparison
```

During a scan of thousands of files, one unreadable file is not exceptional: the solution uses the `error_code` overloads everywhere, collects the messages, and continues. The iterator advances with `it.increment(ec)` instead of `++it` (which throws).

**TOCTOU** (time-of-check to time-of-use): the filesystem can change between `fs::exists(p)` and opening `p`. Do not check first; just try the operation, and handle the error.

## Streams

```cpp
#include <fstream>

std::ofstream out("report.txt");                  // text mode, truncates
out << "total " << 42 << '\n';
std::ofstream log("app.log", std::ios::app);      // append

std::ifstream in("data.txt");
if (!in) { /* could not open */ }
for (std::string line; std::getline(in, line);) { ... }

std::ifstream bin("img.jpg", std::ios::binary);   // no newline translation (matters on Windows)
std::array<char, 65536> buf;
while (bin.read(buf.data(), buf.size()) || bin.gcount() > 0) {
    consume(buf.data(), bin.gcount());            // the last block is shorter: use gcount()
}
```

Stream **state flags**:

| Flag | Meaning | Test |
|------|---------|------|
| `eofbit` | reached end of file | `in.eof()` |
| `failbit` | an operation failed: a parse error, or a read that hit EOF before it got everything | `in.fail()`, `!in` |
| `badbit` | an I/O error; the stream is unusable | `in.bad()` |

The idiom `while (std::getline(in, line))` works because the stream converts to `false` when a read fails. A loop on `while (!in.eof())` is wrong: it runs once more after the last line.

- A stream closes its file in its destructor (RAII), and flushes on close. `std::endl` flushes on **every** line: write `'\n'` unless you need a flush.
- `std::ios::sync_with_stdio(false)` speeds up `std::cin`/`std::cout` when you do not mix them with C's `stdio`.
- Read a whole file: `std::string s(std::istreambuf_iterator<char>(in), {});` (exercise 11 does this).
- Streams report *that* an error happened, not *which*; `errno` after a failed open usually says, but the standard does not guarantee it.

## Formatting

```cpp
std::println("{:<10}|{:>8.2f}|{:#x}|{:+d}", "name", 3.14159, 255, 7);   // "name      |    3.14|0xff|+7"
std::string s = std::format("{} x {}", g.paths.size(), human_size(g.size));
std::println(stderr, "dupfind: {}", msg);    // to a FILE*
```

`std::format` checks the format string at compile time, is type-safe, and supports ranges and user types (with a `std::formatter` specialization). `std::print` (C++23) writes directly, and handles Unicode output correctly on Windows consoles.

## Debugging tips

- `strace -f -e trace=%file,read ./prog` (package `strace`) shows every path the program touches and every read, with the errors (`openat(..., "x") = -1 ENOENT`). On macOS, `dtruss` or `fs_usage`.
- `ls -l /proc/<pid>/fd` lists the files a running process has open.
- In gdb/lldb, `print p` on a `fs::path` shows the path with the libstdc++ pretty-printers: `filesystem::path "/tmp/x" = {...}` (as exercise 10's backtrace showed).
- Test error paths deliberately: `chmod 000` a file, point at a missing directory, fill a small `tmpfs`, or pass a file where a directory is expected (`ENOTDIR`: "Not a directory").

## Common pitfalls

- `while (!in.eof())`.
- Reading a binary file in text mode on Windows: `\r\n` translation and Ctrl-Z end the data early.
- `fs::remove_all` on a path built from user input without checks.
- Assuming paths are UTF-8 strings: on POSIX they are arbitrary bytes, except `/` and NUL.
- Holding a `directory_entry`'s cached status after the file changed: call `e.refresh()`.
- Exceptions escaping from a long scan because one file disappeared midway: use the `error_code` overloads.

## Further reading

- cppreference: *Filesystem library*, *Input/output library*, `std::format`
- Nicolai Josuttis, *C++17 – The Complete Guide*, chapters on `std::filesystem`
