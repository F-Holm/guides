// Counting primes below n in three ways, to compare work distribution.
#pragma once

#include <cstddef>
#include <cstdint>

namespace conc {

bool is_prime(std::uint64_t n);

std::uint64_t count_primes_serial(std::uint64_t n);

// Static partitioning: thread i checks one contiguous slice. Unbalanced: big
// numbers take longer to test, so the last slices finish later.
std::uint64_t count_primes_static(std::uint64_t n, unsigned threads);

// Dynamic partitioning: threads grab chunks from a shared std::atomic cursor
// until none is left; per-thread counts are added at the end.
std::uint64_t count_primes_dynamic(std::uint64_t n, unsigned threads, std::uint64_t chunk = 4096);

// One future per chunk on a ThreadPool.
std::uint64_t count_primes_pool(std::uint64_t n, unsigned threads, std::uint64_t chunk = 65536);

} // namespace conc
