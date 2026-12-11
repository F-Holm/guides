// ready: a worker prepares some data, then sets a flag; main waits for the
// flag and prints the data.
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

namespace {
// FIX: a plain bool written by one thread and read by another is a data race:
// undefined behavior. The compiler may read it once and loop forever (g++ -O1),
// or delete the empty loop (-O2). The flag and the data are now protected by a
// mutex, and main sleeps on a condition variable instead of spinning.
// (std::atomic<bool> with wait()/notify_one() is also correct, and TSan agrees,
// but valgrind's helgrind only understands pthread primitives, and reports a
// race on `data` that does not exist.)
std::mutex m;
std::condition_variable cv;
bool ready = false;
std::string data;
} // namespace

int main() {
    std::jthread worker([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));  // some work
        {
            std::lock_guard lock(m);
            data = "prepared by the worker";
            ready = true;
        }
        cv.notify_one();
    });
    std::unique_lock lock(m);
    cv.wait(lock, [] { return ready; });
    std::cout << data << '\n';
}
