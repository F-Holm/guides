// dedup: finds files with identical contents.
//   1. walk the directories, and group regular files by size (cheap: no reads);
//   2. within each same-size group, group by a hash of the contents;
//   3. confirm each hash group byte by byte (hashes can collide).
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace dedup {

namespace fs = std::filesystem;

struct Options {
    std::uintmax_t min_size = 1;  // empty files are all "duplicates": skip them by default
    bool follow_symlinks = false;
};

struct Group {
    std::uintmax_t size = 0;
    std::vector<fs::path> paths;  // sorted
};

struct ScanResult {
    std::vector<Group> groups;  // largest files first, then by first path
    std::vector<std::string> errors;
    std::size_t files = 0;      // regular files considered
};

ScanResult scan(const std::vector<fs::path> &roots, const Options &opts);

// FNV-1a, 64 bits, over the file's bytes, read in binary mode in 64 KiB blocks.
std::uint64_t hash_file(const fs::path &path, std::error_code &ec);

// True if both files have exactly the same bytes.
bool same_contents(const fs::path &a, const fs::path &b, std::error_code &ec);

// 1536 -> "1.5 KiB"
std::string human_size(std::uintmax_t bytes);

} // namespace dedup
