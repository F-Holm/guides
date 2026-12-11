// Signal<Args...>: a publisher that does not keep its subscribers alive.
// subscribe() returns a Subscription token (a std::shared_ptr); the signal only
// keeps a std::weak_ptr to it. Destroying the token unsubscribes.
#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

namespace smart {

template <typename... Args>
class Signal {
public:
    using Slot = std::function<void(Args...)>;
    using Subscription = std::shared_ptr<Slot>;

    [[nodiscard]] Subscription subscribe(Slot slot) {
        auto token = std::make_shared<Slot>(std::move(slot));
        slots_.push_back(token);
        return token;
    }

    // Calls every live subscriber; drops the expired ones. Returns how many ran.
    std::size_t emit(Args... args) {
        std::size_t called = 0;
        std::erase_if(slots_, [&](const std::weak_ptr<Slot> &weak) {
            std::shared_ptr<Slot> slot = weak.lock();  // keeps it alive during the call
            if (!slot) {
                return true;
            }
            (*slot)(args...);
            ++called;
            return false;
        });
        return called;
    }

private:
    std::vector<std::weak_ptr<Slot>> slots_;
};

} // namespace smart
