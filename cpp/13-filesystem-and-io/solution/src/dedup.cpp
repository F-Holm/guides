#include "dedup/dedup.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <format>
#include <fstream>
#include <map>
#include <set>
#include <unordered_map>

namespace dedup {

namespace {

constexpr std::size_t block_size = 64 * 1024;

// Opens a file for binary reading; sets ec from errno on failure.
std::ifstream open_binary(const fs::path &p, std::error_code &ec) {
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        ec = std::error_code(errno ? errno : EIO, std::generic_category());
    }
    return in;
}

std::string describe(const fs::path &p, const std::error_code &ec) { return std::format("{}: {}", p.string(), ec.message()); }

} // namespace

std::uint64_t hash_file(const fs::path &path, std::error_code &ec) {
    ec.clear();
    std::ifstream in = open_binary(path, ec);
    if (ec) {
        return 0;
    }
    std::uint64_t h = 14695981039346656037ULL;  // FNV offset basis
    std::array<char, block_size> buf;
    while (in) {
        in.read(buf.data(), buf.size());
        // gcount(): how many bytes the last read really got (the last block is short)
        for (std::streamsize i = 0; i < in.gcount(); ++i) {
            h ^= static_cast<unsigned char>(buf[static_cast<std::size_t>(i)]);
            h *= 1099511628211ULL;  // FNV prime
        }
    }
    if (in.bad()) {  // eof (and the fail that comes with it) is expected; bad is an I/O error
        ec = std::make_error_code(std::errc::io_error);
    }
    return h;
}

bool same_contents(const fs::path &a, const fs::path &b, std::error_code &ec) {
    ec.clear();
    std::ifstream fa = open_binary(a, ec);
    if (ec) {
        return false;
    }
    std::ifstream fb = open_binary(b, ec);
    if (ec) {
        return false;
    }
    std::array<char, block_size> ba, bb;
    while (true) {
        fa.read(ba.data(), ba.size());
        fb.read(bb.data(), bb.size());
        if (fa.gcount() != fb.gcount() || !std::equal(ba.begin(), ba.begin() + fa.gcount(), bb.begin())) {
            return false;
        }
        if (!fa || !fb) {
            return !fa && !fb && !fa.bad() && !fb.bad();
        }
    }
}

ScanResult scan(const std::vector<fs::path> &roots, const Options &opts) {
    ScanResult result;
    std::set<fs::path> seen;  // canonical paths: overlapping roots count each file once
    std::unordered_map<std::uintmax_t, std::vector<fs::path>> by_size;

    for (const fs::path &root : roots) {
        std::error_code ec;
        auto dir_opts = fs::directory_options::skip_permission_denied;
        if (opts.follow_symlinks) {
            dir_opts |= fs::directory_options::follow_directory_symlink;
        }
        fs::recursive_directory_iterator it(root, dir_opts, ec), end;
        if (ec) {
            result.errors.push_back(describe(root, ec));
            continue;
        }
        // The error_code overloads never throw: an unreadable file or directory
        // is reported, and the walk continues.
        for (; it != end; it.increment(ec)) {
            if (ec) {
                result.errors.push_back(describe(it->path(), ec));
                ec.clear();
                continue;
            }
            const fs::directory_entry &entry = *it;
            const bool regular = opts.follow_symlinks ? entry.is_regular_file(ec) : entry.is_regular_file(ec) && !entry.is_symlink(ec);
            if (ec || !regular) {
                continue;
            }
            std::uintmax_t size = entry.file_size(ec);
            if (ec) {
                result.errors.push_back(describe(entry.path(), ec));
                continue;
            }
            fs::path canonical = fs::weakly_canonical(entry.path(), ec);
            if (ec || !seen.insert(canonical).second || size < opts.min_size) {
                continue;
            }
            ++result.files;
            by_size[size].push_back(entry.path());
        }
    }

    for (auto &[size, paths] : by_size) {
        if (paths.size() < 2) {
            continue;  // a unique size cannot have a duplicate: never read
        }
        std::map<std::uint64_t, std::vector<fs::path>> by_hash;
        for (const fs::path &p : paths) {
            std::error_code ec;
            std::uint64_t h = hash_file(p, ec);
            if (ec) {
                result.errors.push_back(describe(p, ec));
            } else {
                by_hash[h].push_back(p);
            }
        }
        for (auto &[h, candidates] : by_hash) {
            // Split the candidates into groups of truly identical files.
            while (candidates.size() >= 2) {
                std::vector<fs::path> same{candidates.front()}, rest;
                for (std::size_t i = 1; i < candidates.size(); ++i) {
                    std::error_code ec;
                    if (same_contents(candidates.front(), candidates[i], ec)) {
                        same.push_back(candidates[i]);
                    } else if (ec) {
                        result.errors.push_back(describe(candidates[i], ec));
                    } else {
                        rest.push_back(candidates[i]);
                    }
                }
                if (same.size() >= 2) {
                    std::ranges::sort(same);
                    result.groups.push_back({size, std::move(same)});
                }
                candidates = std::move(rest);
            }
        }
    }
    std::ranges::sort(result.groups, [](const Group &a, const Group &b) {
        return a.size != b.size ? a.size > b.size : a.paths.front() < b.paths.front();
    });
    return result;
}

std::string human_size(std::uintmax_t bytes) {
    constexpr std::array units{"B", "KiB", "MiB", "GiB", "TiB"};
    auto value = static_cast<double>(bytes);
    std::size_t u = 0;
    while (value >= 1024 && u + 1 < units.size()) {
        value /= 1024;
        ++u;
    }
    return u == 0 ? std::format("{} B", bytes) : std::format("{:.1f} {}", value, units[u]);
}

} // namespace dedup
