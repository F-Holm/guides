// dupfind [-m MIN_BYTES] [-L] DIR...: lists groups of files with identical contents.
// Exit status: 0 no duplicates, 1 duplicates found, 2 usage error. Problems with
// individual files are reported on stderr, and do not stop the scan.
#include <cstdlib>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "dedup/dedup.hpp"

int main(int argc, char *argv[]) {
    dedup::Options opts;
    std::vector<dedup::fs::path> roots;
    for (int i = 1; i < argc; ++i) {
        std::string_view a = argv[i];
        if (a == "-m" && i + 1 < argc) {
            opts.min_size = std::stoull(argv[++i]);
        } else if (a == "-L") {
            opts.follow_symlinks = true;
        } else if (a.starts_with('-')) {
            roots.clear();
            break;
        } else {
            roots.emplace_back(a);
        }
    }
    if (roots.empty()) {
        std::println(stderr, "usage: dupfind [-m MIN_BYTES] [-L] DIR...");
        return 2;
    }

    dedup::ScanResult r = dedup::scan(roots, opts);
    for (const std::string &e : r.errors) {
        std::println(stderr, "dupfind: {}", e);
    }
    std::uintmax_t wasted = 0;
    for (const dedup::Group &g : r.groups) {
        std::println("{} x {}:", g.paths.size(), dedup::human_size(g.size));
        for (const auto &p : g.paths) {
            std::println("  {}", p.string());
        }
        wasted += g.size * (g.paths.size() - 1);
    }
    std::println("{} files, {} duplicate groups, {} reclaimable", r.files, r.groups.size(), dedup::human_size(wasted));
    return r.groups.empty() ? 0 : 1;
}
