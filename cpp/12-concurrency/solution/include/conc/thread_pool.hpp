// ThreadPool: a fixed set of std::jthread workers running submitted tasks.
// submit() returns a std::future for the task's result (or its exception).
// The destructor runs every task already submitted, then joins the workers.
#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <vector>

namespace conc {

class ThreadPool {
public:
    explicit ThreadPool(std::size_t threads = std::thread::hardware_concurrency());
    ~ThreadPool();

    ThreadPool(const ThreadPool &) = delete;
    ThreadPool &operator=(const ThreadPool &) = delete;

    template <typename F, typename... Args>
    auto submit(F &&f, Args &&...args) -> std::future<std::invoke_result_t<F, Args...>> {
        using R = std::invoke_result_t<F, Args...>;
        // packaged_task stores the result or the exception in the shared state
        // that the future reads. It is move-only, hence std::move_only_function.
        std::packaged_task<R()> task(
            [f = std::forward<F>(f), ... args = std::forward<Args>(args)]() mutable { return std::invoke(std::move(f), std::move(args)...); });
        std::future<R> result = task.get_future();
        {
            std::lock_guard lock(mutex_);
            if (stopping_) {
                throw std::runtime_error("ThreadPool: submit after shutdown");
            }
            tasks_.emplace(std::move(task));
        }
        cv_.notify_one();
        return result;
    }

    std::size_t size() const { return workers_.size(); }

private:
    void work(std::stop_token stop);

    std::mutex mutex_;
    std::condition_variable_any cv_;  // _any: its wait() also accepts a stop_token
    std::queue<std::move_only_function<void()>> tasks_;
    bool stopping_ = false;
    std::vector<std::jthread> workers_;  // last member: destroyed (joined) first
};

} // namespace conc
