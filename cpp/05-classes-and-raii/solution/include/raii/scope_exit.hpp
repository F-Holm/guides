// ScopeExit: runs a function when the scope ends (normally or by an exception),
// unless dismissed. A general-purpose RAII object for one-off cleanups.
#pragma once

#include <utility>

namespace raii {

template <typename F>
class [[nodiscard]] ScopeExit {
public:
    explicit ScopeExit(F f) noexcept(noexcept(F(std::move(f)))) : f_(std::move(f)) {}
    ~ScopeExit() {
        if (active_) {
            f_();
        }
    }
    ScopeExit(const ScopeExit &) = delete;
    ScopeExit &operator=(const ScopeExit &) = delete;

    void dismiss() noexcept { active_ = false; }

private:
    F f_;
    bool active_ = true;
};

} // namespace raii
