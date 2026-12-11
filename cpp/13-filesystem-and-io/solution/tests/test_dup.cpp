// Builds a directory tree in a temporary directory with std::filesystem, then
// checks what scan() finds in it.
#include <cstdlib>
#include <fstream>
#include <print>
#include <string>
#include <unistd.h>
#include <vector>

#include "dedup/dedup.hpp"

using namespace dedup;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

void write(const fs::path &p, const std::string &data) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << data;  // a temporary stream: closed (flushed) at the semicolon
}

std::vector<std::string> names(const Group &g, const fs::path &base) {
    std::vector<std::string> out;
    for (const auto &p : g.paths) {
        out.push_back(p.lexically_relative(base).generic_string());
    }
    return out;
}
} // namespace

int main() {
    const fs::path base = fs::temp_directory_path() / ("dup-test-" + std::to_string(::getpid()));
    fs::remove_all(base);
    const std::string big(200'000, 'x');
    write(base / "a.txt", "hello\n");
    write(base / "sub/b.txt", "hello\n");
    write(base / "sub/deeper/c.txt", "hello\n");
    write(base / "d.txt", "hellp\n");        // same size, different contents
    write(base / "e.txt", "unique size");
    write(base / "empty1", "");
    write(base / "empty2", "");
    write(base / "big1.bin", big);
    write(base / "big2.bin", big.substr(0, big.size() - 1) + "y");  // differs in the last block only
    write(base / "big3.bin", big);
    fs::create_symlink(base / "a.txt", base / "link-to-a");  // skipped unless -L

    // hash and compare
    std::error_code ec;
    CHECK(hash_file(base / "a.txt", ec) == hash_file(base / "sub/b.txt", ec) && !ec);
    CHECK(hash_file(base / "a.txt", ec) != hash_file(base / "d.txt", ec));
    CHECK(hash_file(base / "empty1", ec) == 14695981039346656037ULL);  // the FNV basis: no bytes hashed
    CHECK(same_contents(base / "big1.bin", base / "big3.bin", ec) && !same_contents(base / "big1.bin", base / "big2.bin", ec));
    hash_file(base / "missing", ec);
    CHECK(ec == std::errc::no_such_file_or_directory);

    ScanResult r = scan({base}, {});
    CHECK(r.files == 8);  // 10 files - 2 empty; the symlink is not counted
    CHECK(r.groups.size() == 2 && r.errors.empty());
    CHECK((names(r.groups[0], base) == std::vector<std::string>{"big1.bin", "big3.bin"}));
    CHECK((names(r.groups[1], base) == std::vector<std::string>{"a.txt", "sub/b.txt", "sub/deeper/c.txt"}));

    r = scan({base, base / "sub"}, {});  // overlapping roots: each file once
    CHECK(r.groups.size() == 2 && r.groups[1].paths.size() == 3);

    r = scan({base}, {.min_size = 0, .follow_symlinks = true});  // designated initializers (C++20)
    CHECK(r.groups.size() == 3);  // + the empty files; the link resolves to a.txt, already seen
    r = scan({base}, {.min_size = 1000});
    CHECK(r.groups.size() == 1 && r.groups[0].size == 200'000);

    r = scan({base / "nope"}, {});
    CHECK(r.errors.size() == 1 && r.errors[0].ends_with("No such file or directory"));

    if (::geteuid() != 0) {  // root can read anything
        fs::permissions(base / "sub/deeper/c.txt", fs::perms::none);
        r = scan({base}, {});
        CHECK(r.errors.size() == 1 && r.errors[0].ends_with("c.txt: Permission denied"));
        CHECK(r.groups.size() == 2 && r.groups[1].paths.size() == 2);
        fs::permissions(base / "sub/deeper/c.txt", fs::perms::owner_read | fs::perms::owner_write);
    }

    CHECK(human_size(0) == "0 B" && human_size(1023) == "1023 B" && human_size(1536) == "1.5 KiB" &&
          human_size(5ULL << 30) == "5.0 GiB");

    fs::remove_all(base);
    if (failures == 0) {
        std::println("test_dup: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
