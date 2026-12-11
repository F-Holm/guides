// race: four threads increment shared counters 1,000,000 times each.
//   plain int        a DATA RACE: undefined behavior; usually loses updates
//   std::atomic<int> correct, lock-free
//   int + std::mutex correct, slower
// Build with `make MODE=tsan` and run it: ThreadSanitizer reports the race.
#include <atomic>
#include <mutex>
#include <print>
#include <thread>
#include <vector>

int main() {
    constexpr int threads = 4, per_thread = 1'000'000;
    int plain = 0;
    std::atomic<int> atomic{0};
    int locked = 0;
    std::mutex m;
    {
        std::vector<std::jthread> pool;
        for (int t = 0; t < threads; ++t) {
            pool.emplace_back([&] {
                for (int i = 0; i < per_thread; ++i) {
                    ++plain;  // read, add, write: another thread can interleave
                    atomic.fetch_add(1, std::memory_order_relaxed);
                    std::lock_guard lock(m);
                    ++locked;
                }
            });
        }
    }
    std::println("expected {}", threads * per_thread);
    std::println("plain    {}", plain);
    std::println("atomic   {}", atomic.load());
    std::println("mutex    {}", locked);
}
