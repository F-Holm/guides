#include "conc/thread_pool.hpp"

namespace conc {

ThreadPool::ThreadPool(std::size_t threads) {
    if (threads == 0) {
        threads = 1;
    }
    workers_.reserve(threads);
    for (std::size_t i = 0; i < threads; ++i) {
        // jthread passes its own stop_token as the first argument.
        workers_.emplace_back([this](std::stop_token st) { work(st); });
    }
}

ThreadPool::~ThreadPool() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    for (auto &w : workers_) {
        w.request_stop();  // wakes waits on cv_ with this token
    }
    workers_.clear();  // each jthread joins in its destructor
}

void ThreadPool::work(std::stop_token stop) {
    while (true) {
        std::move_only_function<void()> task;
        {
            std::unique_lock lock(mutex_);
            // Returns when a task is available or a stop is requested.
            cv_.wait(lock, stop, [&] { return !tasks_.empty(); });
            if (tasks_.empty()) {
                return;  // stop requested and nothing left: drain, then exit
            }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        task();  // outside the lock: other workers can take tasks meanwhile
    }
}

} // namespace conc
