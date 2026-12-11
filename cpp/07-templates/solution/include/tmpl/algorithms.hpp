// Generic algorithms constrained with concepts.
#pragma once

#include <concepts>
#include <format>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

namespace tmpl {

// A concept: a named compile-time predicate on types.
template <typename T>
concept Number = (std::integral<T> && !std::same_as<T, bool>) || std::floating_point<T>;

// Any input range whose elements are numbers: a std::vector<int>, a
// std::list<double>, a RingBuffer<float, 8>, an array, a view...
template <typename R>
concept NumberRange = std::ranges::input_range<R> && Number<std::ranges::range_value_t<R>>;

// Abbreviated template syntax: `const NumberRange auto &` is a constrained template parameter.
constexpr std::optional<double> mean(const NumberRange auto &values) {
    double sum = 0;
    std::size_t n = 0;
    for (auto x : values) {
        sum += static_cast<double>(x);
        ++n;
    }
    if (n == 0) {
        return std::nullopt;
    }
    return sum / static_cast<double>(n);
}

template <NumberRange R>
constexpr std::optional<std::pair<std::ranges::range_value_t<R>, std::ranges::range_value_t<R>>> min_max(const R &values) {
    auto it = std::ranges::begin(values);
    auto end = std::ranges::end(values);
    if (it == end) {
        return std::nullopt;
    }
    auto lo = *it, hi = *it;
    for (++it; it != end; ++it) {
        lo = *it < lo ? *it : lo;
        hi = hi < *it ? *it : hi;
    }
    return std::pair{lo, hi};
}

// A variadic template with a fold expression. The common type is computed at
// compile time: sum(1, 2.5) is a double, sum(1, 2) an int.
template <Number... Ts>
    requires(sizeof...(Ts) > 0)
constexpr std::common_type_t<Ts...> sum(Ts... values) {
    return (values + ...);
}

// join(", ", 1, "two", 3.5) == "1, two, 3.5": any mix of formattable types.
template <typename... Ts>
std::string join(std::string_view sep, const Ts &...values) {
    std::string out;
    bool first = true;
    // [[maybe_unused]]: with zero values the fold below is empty, and GCC would
    // warn that `append` is never called.
    [[maybe_unused]] auto append = [&](const auto &value) {
        if (!first) {
            out += sep;
        }
        first = false;
        out += std::format("{}", value);
    };
    (append(values), ...);
    return out;
}

// if constexpr: a branch per kind of type, chosen at compile time; the other
// branches are not even instantiated.
template <typename T>
std::string describe(const T &value) {
    if constexpr (std::same_as<T, bool>) {
        return value ? "bool true" : "bool false";
    } else if constexpr (std::integral<T>) {
        return std::format("integer {} ({} bytes)", value, sizeof(T));
    } else if constexpr (std::floating_point<T>) {
        return std::format("floating {:.3f}", value);
    } else if constexpr (std::ranges::range<T>) {
        return std::format("range of {} elements", std::ranges::distance(value));
    } else {
        return "something else";
    }
}

} // namespace tmpl
