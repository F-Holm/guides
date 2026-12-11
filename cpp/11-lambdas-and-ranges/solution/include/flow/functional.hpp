// Small lambda techniques: stateful lambdas, composition, recursion, memoization.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <utility>

namespace flow {

// A lambda with its own state: the init capture `n = start` creates a member,
// and `mutable` lets operator() modify it. Each copy has its own counter.
inline auto make_counter(int start = 0) {
    return [n = start]() mutable { return n++; };
}

// compose(f, g, h)(x) == f(g(h(x))). A variadic generic lambda; the functions
// are captured by value (moved in), so the result can outlive the arguments.
// It recurses through `self` (deducing this, C++23): a lambda variable cannot
// name itself in its own initializer.
inline constexpr auto compose = [](this auto const &self, auto f, auto... rest) {
    if constexpr (sizeof...(rest) == 0) {
        return f;
    } else {
        return [f = std::move(f), inner = self(std::move(rest)...)](auto &&x) {
            return f(inner(std::forward<decltype(x)>(x)));
        };
    }
};

// A recursive lambda through an explicit object parameter ("deducing this",
// C++23): `self` is the lambda itself.
inline constexpr auto fib = [](this auto const &self, int n) -> std::uint64_t {
    return n < 2 ? static_cast<std::uint64_t>(n) : self(n - 1) + self(n - 2);
};

// Wraps a function of one argument with a cache. std::function erases the
// type of f, so different lambdas give the same Memoized type.
template <typename Arg, typename Result>
class Memoized {
public:
    explicit Memoized(std::function<Result(Memoized &, Arg)> f) : f_(std::move(f)) {}
    Result operator()(Arg a) {
        if (auto it = cache_.find(a); it != cache_.end()) {
            return it->second;
        }
        Result r = f_(*this, a);  // the function may call back into the memo
        cache_.emplace(a, r);
        return r;
    }
    std::size_t calls() const { return cache_.size(); }

private:
    std::function<Result(Memoized &, Arg)> f_;
    std::map<Arg, Result> cache_;
};

} // namespace flow
