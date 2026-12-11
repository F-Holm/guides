// lookup_bench [N]: the same lookups in std::map, std::unordered_map, a sorted
// std::vector (binary search) and an unsorted std::vector (linear search).
// Timings depend on the machine; compare their ratios, not their values.
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <map>
#include <numeric>
#include <print>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

template <typename F>
void measure(const char *name, F &&lookups) {
    auto t0 = std::chrono::steady_clock::now();
    long found = lookups();
    auto t1 = std::chrono::steady_clock::now();
    std::println("{:<28} {:>10.3f} ms   (found {})", name, std::chrono::duration<double, std::milli>(t1 - t0).count(), found);
}

} // namespace

int main(int argc, char *argv[]) {
    const int n = argc > 1 ? std::atoi(argv[1]) : 100'000;
    const int queries = 200'000;
    std::mt19937 rng(42);  // fixed seed: the same data every run
    std::vector<int> keys(static_cast<std::size_t>(n));
    std::iota(keys.begin(), keys.end(), 0);
    std::ranges::shuffle(keys, rng);
    std::uniform_int_distribution<int> pick(0, 2 * n);  // about half the queries miss
    std::vector<int> qs(queries);
    std::ranges::generate(qs, [&] { return pick(rng); });

    std::map<int, int> tree;
    std::unordered_map<int, int> hash;
    hash.reserve(keys.size());
    for (int k : keys) {
        tree.emplace(k, k);
        hash.emplace(k, k);
    }
    std::vector<int> sorted = keys;
    std::ranges::sort(sorted);

    std::println("{} keys, {} lookups", n, queries);
    measure("std::map::contains", [&] { return std::ranges::count_if(qs, [&](int q) { return tree.contains(q); }); });
    measure("std::unordered_map::contains", [&] { return std::ranges::count_if(qs, [&](int q) { return hash.contains(q); }); });
    measure("sorted vector binary_search", [&] {
        return std::ranges::count_if(qs, [&](int q) { return std::ranges::binary_search(sorted, q); });
    });
    if (n <= 20'000) {  // O(N) per lookup: too slow for large N
        measure("unsorted vector std::find", [&] {
            return std::ranges::count_if(qs, [&](int q) { return std::ranges::find(keys, q) != keys.end(); });
        });
    }
    return EXIT_SUCCESS;
}
