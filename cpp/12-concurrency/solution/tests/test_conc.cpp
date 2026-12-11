#include <atomic>
#include <chrono>
#include <cstdlib>
#include <latch>
#include <memory>
#include <print>
#include <stdexcept>
#include <thread>
#include <vector>

#include "conc/blocking_queue.hpp"
#include "conc/primes.hpp"
#include "conc/thread_pool.hpp"

using namespace conc;
using namespace std::chrono_literals;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

void primes() {
    CHECK(!is_prime(0) && !is_prime(1) && is_prime(2) && is_prime(3) && !is_prime(4) && is_prime(97) && !is_prime(91));
    CHECK(count_primes_serial(100) == 25 && count_primes_serial(100'000) == 9592);
    for (unsigned t : {1u, 3u, 8u}) {
        CHECK(count_primes_static(100'000, t) == 9592);
        CHECK(count_primes_dynamic(100'000, t, 1000) == 9592);
        CHECK(count_primes_pool(100'000, t, 7000) == 9592);
    }
    CHECK(count_primes_static(10, 16) == 4);  // more threads than numbers
}

void pool() {
    {
        ThreadPool p(4);
        auto f = p.submit([](int a, int b) { return a * b; }, 6, 7);
        CHECK(f.get() == 42);
        auto bad = p.submit([]() -> int { throw std::runtime_error("boom"); });
        bool threw = false;
        try {
            bad.get();  // the task's exception is rethrown here
        } catch (const std::runtime_error &) {
            threw = true;
        }
        CHECK(threw);
        auto moved = p.submit([v = std::make_unique<int>(5)] { return *v; });  // move-only task
        CHECK(moved.get() == 5);
    }
    std::atomic<int> done{0};
    {
        ThreadPool p(2);
        for (int i = 0; i < 100; ++i) {
            (void)p.submit([&] {
                std::this_thread::sleep_for(100us);
                ++done;
            });
        }
    }  // the destructor drains the queue
    CHECK(done == 100);

    // All 4 tasks must run at the same time to pass the latch: proves 4 workers.
    {
        ThreadPool p(4);
        std::latch all_started(4);
        std::vector<std::future<void>> fs;
        for (int i = 0; i < 4; ++i) {
            fs.push_back(p.submit([&] { all_started.arrive_and_wait(); }));
        }
        for (auto &f : fs) {
            CHECK(f.wait_for(5s) == std::future_status::ready);
        }
    }
}

void queue() {
    BlockingQueue<int> q(8);
    constexpr int producers = 3, items = 1000;
    std::atomic<long> sum{0};
    std::atomic<int> consumed{0};
    {
        std::vector<std::jthread> consumers;
        for (int c = 0; c < 4; ++c) {
            consumers.emplace_back([&] {
                while (auto v = q.pop()) {
                    sum += *v;
                    ++consumed;
                }
            });
        }
        {
            std::vector<std::jthread> prods;
            for (int p = 0; p < producers; ++p) {
                prods.emplace_back([&] {
                    for (int i = 1; i <= items; ++i) {
                        q.push(i);
                    }
                });
            }
        }  // producers joined
        q.close();
    }  // consumers drain and exit
    CHECK(consumed == producers * items && sum == producers * (items * (items + 1L) / 2));
    CHECK(!q.push(1) && !q.pop());

    BlockingQueue<int> small(1);
    CHECK(small.push(1));
    std::jthread blocked([&] { CHECK(!small.push(2)); });  // blocks: the queue is full
    std::this_thread::sleep_for(20ms);
    small.close();  // wakes it, and the push fails
}

void stop_token() {
    std::atomic<int> ticks{0};
    {
        std::jthread worker([&](std::stop_token st) {
            while (!st.stop_requested()) {
                ++ticks;
                std::this_thread::sleep_for(1ms);
            }
        });
        std::this_thread::sleep_for(20ms);
    }  // ~jthread: request_stop(), then join()
    int after = ticks;
    std::this_thread::sleep_for(10ms);
    CHECK(after > 0 && ticks == after);
}

} // namespace

int main() {
    primes();
    pool();
    queue();
    stop_token();
    if (failures == 0) {
        std::println("test_conc: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
