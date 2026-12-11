#include "conc/primes.hpp"

#include <algorithm>
#include <atomic>
#include <future>
#include <numeric>
#include <thread>
#include <vector>

#include "conc/thread_pool.hpp"

namespace conc {

bool is_prime(std::uint64_t n) {
    if (n < 2) {
        return false;
    }
    if (n % 2 == 0) {
        return n == 2;
    }
    for (std::uint64_t d = 3; d * d <= n; d += 2) {
        if (n % d == 0) {
            return false;
        }
    }
    return true;
}

namespace {
std::uint64_t count_range(std::uint64_t lo, std::uint64_t hi) {
    std::uint64_t c = 0;
    for (std::uint64_t i = lo; i < hi; ++i) {
        c += is_prime(i) ? 1 : 0;
    }
    return c;
}
} // namespace

std::uint64_t count_primes_serial(std::uint64_t n) { return count_range(0, n); }

std::uint64_t count_primes_static(std::uint64_t n, unsigned threads) {
    std::vector<std::uint64_t> counts(threads, 0);  // one slot per thread: no sharing, no lock
    {
        std::vector<std::jthread> pool;
        const std::uint64_t slice = (n + threads - 1) / threads;
        for (unsigned t = 0; t < threads; ++t) {
            pool.emplace_back([&counts, t, slice, n] {
                const std::uint64_t lo = std::min<std::uint64_t>(n, t * slice);
                counts[t] = count_range(lo, std::min(n, lo + slice));
            });
        }
    }  // the jthreads join here
    return std::accumulate(counts.begin(), counts.end(), std::uint64_t{0});
}

std::uint64_t count_primes_dynamic(std::uint64_t n, unsigned threads, std::uint64_t chunk) {
    std::atomic<std::uint64_t> next{0};
    std::atomic<std::uint64_t> total{0};
    {
        std::vector<std::jthread> pool;
        for (unsigned t = 0; t < threads; ++t) {
            pool.emplace_back([&] {
                std::uint64_t mine = 0;
                while (true) {
                    // fetch_add is one indivisible read-modify-write: two
                    // threads can never get the same chunk.
                    const std::uint64_t lo = next.fetch_add(chunk, std::memory_order_relaxed);
                    if (lo >= n) {
                        break;
                    }
                    mine += count_range(lo, std::min(n, lo + chunk));
                }
                total.fetch_add(mine, std::memory_order_relaxed);  // once per thread, not per prime
            });
        }
    }
    return total.load();
}

std::uint64_t count_primes_pool(std::uint64_t n, unsigned threads, std::uint64_t chunk) {
    ThreadPool pool(threads);
    std::vector<std::future<std::uint64_t>> parts;
    for (std::uint64_t lo = 0; lo < n; lo += chunk) {
        parts.push_back(pool.submit(count_range, lo, std::min(n, lo + chunk)));
    }
    std::uint64_t total = 0;
    for (auto &f : parts) {
        total += f.get();  // blocks until that chunk is done
    }
    return total;
}

} // namespace conc
