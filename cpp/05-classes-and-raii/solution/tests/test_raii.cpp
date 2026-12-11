// Checks that every resource is released exactly once: open descriptors are
// counted in /dev/fd, Buffer arrays with Buffer::live_allocations(), and
// AddressSanitizer (make MODE=asan test) catches double frees and leaks.
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <print>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include "raii/buffer.hpp"
#include "raii/mapped_file.hpp"
#include "raii/scope_exit.hpp"
#include "raii/temp_dir.hpp"
#include "raii/unique_fd.hpp"

namespace fs = std::filesystem;

namespace {

int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)  // explicit operator bool needs a cast here

long open_fds() {
    // Counting the entries of /dev/fd opens one more descriptor for the iteration
    // itself; it is the same in every call, so comparisons are fair.
    return std::distance(fs::directory_iterator("/dev/fd"), fs::directory_iterator{});
}

template <typename F>
std::error_code system_error_of(F f) {
    try {
        f();
    } catch (const std::system_error &e) {
        return e.code();
    }
    return {};
}

void write_file(const fs::path &p, const std::string &content) {
    std::ofstream(p) << content;
}

void test_unique_fd(const fs::path &dir) {
    const long base = open_fds();
    write_file(dir / "a.txt", "hello");
    {
        raii::UniqueFd fd = raii::UniqueFd::open(dir / "a.txt", O_RDONLY);
        CHECK(fd && fd.get() >= 0);
        CHECK(open_fds() == base + 1);

        raii::UniqueFd moved(std::move(fd));
        CHECK(!fd && fd.get() == -1);  // NOLINT: checking the moved-from state on purpose
        CHECK(moved);
        CHECK(open_fds() == base + 1);  // still one descriptor, one owner

        raii::UniqueFd other = raii::UniqueFd::open(dir / "a.txt", O_RDONLY);
        CHECK(open_fds() == base + 2);
        other = std::move(moved);  // other's old descriptor is closed
        CHECK(open_fds() == base + 1);

        int raw = other.release();
        CHECK(!other && open_fds() == base + 1);
        raii::UniqueFd adopt(raw);  // re-owned, so it is closed below
    }
    CHECK(open_fds() == base);

    auto ec = system_error_of([&] { raii::UniqueFd::open(dir / "missing", O_RDONLY); });
    CHECK(ec == std::errc::no_such_file_or_directory);
    CHECK(open_fds() == base);
}

void test_mapped_file(const fs::path &dir) {
    const long base = open_fds();
    write_file(dir / "b.txt", "one two\nthree\n");
    write_file(dir / "empty.txt", "");
    {
        raii::MappedFile m(dir / "b.txt");
        CHECK(m.view() == "one two\nthree\n");
        CHECK(open_fds() == base);  // the descriptor is closed once the mapping exists

        raii::MappedFile e(dir / "empty.txt");
        CHECK(e.size() == 0 && e.view().empty());

        raii::MappedFile moved(std::move(m));
        CHECK(moved.view() == "one two\nthree\n" && m.size() == 0);  // NOLINT
        e = std::move(moved);
        CHECK(e.size() == 14);
    }
    CHECK(system_error_of([&] { raii::MappedFile m(dir); }) == std::errc::invalid_argument);
    CHECK(system_error_of([&] { raii::MappedFile m(dir / "missing"); }) == std::errc::no_such_file_or_directory);
    CHECK(open_fds() == base);  // no descriptor leaked by the failed constructors
}

void test_temp_dir() {
    fs::path kept;
    {
        raii::TempDir t("raii-test");
        kept = t.path();
        CHECK(fs::is_directory(kept));
        CHECK((fs::status(kept).permissions() & fs::perms::all) == fs::perms::owner_all);  // 0700
        fs::create_directories(kept / "sub");
        write_file(kept / "sub" / "f.txt", "x");
    }
    CHECK(!fs::exists(kept));  // removed recursively

    raii::TempDir a("raii-a");
    raii::TempDir b("raii-b");
    fs::path pa = a.path(), pb = b.path();
    b = std::move(a);  // b's old directory is removed, a's is now owned by b
    CHECK(!fs::exists(pb) && fs::exists(pa) && b.path() == pa && a.path().empty());  // NOLINT
    raii::TempDir c(std::move(b));
    CHECK(c.path() == pa && b.path().empty());  // NOLINT
}

void test_scope_exit() {
    int runs = 0;
    {
        raii::ScopeExit guard([&] { ++runs; });
    }
    CHECK(runs == 1);
    try {
        raii::ScopeExit guard([&] { ++runs; });
        throw std::runtime_error("boom");
    } catch (const std::runtime_error &) {
    }
    CHECK(runs == 2);  // ran during stack unwinding
    {
        raii::ScopeExit guard([&] { ++runs; });
        guard.dismiss();
    }
    CHECK(runs == 2);
}

void test_buffer() {
    {
        raii::Buffer a("hello");
        raii::Buffer b = a;  // deep copy
        b.append(", world");
        CHECK(a.view() == "hello" && b.view() == "hello, world");
        CHECK(raii::Buffer::live_allocations() == 2);

        a = b;  // copy assignment
        CHECK(a.view() == "hello, world");
        raii::Buffer &same = a;  // self-assignment usually happens through an alias like this
        a = same;                // harmless with copy-and-swap
        CHECK(a.view() == "hello, world");

        raii::Buffer c = std::move(a);  // steals: no new allocation
        CHECK(c.view() == "hello, world" && a.size() == 0);  // NOLINT
        CHECK(raii::Buffer::live_allocations() == 2);

        c = raii::Buffer("short");  // move assignment from a temporary
        CHECK(c.view() == "short");
        for (int i = 0; i < 100; ++i) {
            c.append("0123456789");  // grows by doubling
        }
        CHECK(c.size() == 1005 && c.capacity() >= 1005);
    }
    CHECK(raii::Buffer::live_allocations() == 0);
}

} // namespace

int main() {
    raii::TempDir dir("raii-tests");
    test_unique_fd(dir.path());
    test_mapped_file(dir.path());
    test_temp_dir();
    test_scope_exit();
    test_buffer();
    if (failures == 0) {
        std::println("test_raii: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
