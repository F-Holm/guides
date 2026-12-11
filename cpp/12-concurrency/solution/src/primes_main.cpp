// primes [N] [THREADS]: counts the primes below N four ways and times each.
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <print>
#include <string>
#include <thread>

#include "conc/primes.hpp"

namespace {
template <typename F>
std::uint64_t timed(const char *name, F f) {
    auto t0 = std::chrono::steady_clock::now();
    std::uint64_t r = f();
    auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::println("{:<26} {:>9}  {:>9.1f} ms", name, r, ms);
    return r;
}
} // namespace

int main(int argc, char *argv[]) {
    const std::uint64_t n = argc > 1 ? std::stoull(argv[1]) : 2'000'000;
    const unsigned threads = argc > 2 ? static_cast<unsigned>(std::stoul(argv[2])) : std::max(1u, std::thread::hardware_concurrency());
    std::println("primes below {} with {} threads", n, threads);
    auto a = timed("serial", [&] { return conc::count_primes_serial(n); });
    auto b = timed("static slices (jthread)", [&] { return conc::count_primes_static(n, threads); });
    auto c = timed("dynamic chunks (atomic)", [&] { return conc::count_primes_dynamic(n, threads); });
    auto d = timed("thread pool + futures", [&] { return conc::count_primes_pool(n, threads); });
    return a == b && b == c && c == d ? EXIT_SUCCESS : EXIT_FAILURE;
}
