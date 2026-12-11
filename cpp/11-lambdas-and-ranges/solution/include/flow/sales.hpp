// Sales records, and reports computed with range pipelines.
//   CSV: date,region,product,quantity,unit_price
#pragma once

#include <algorithm>
#include <charconv>
#include <functional>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace flow {

struct Sale {
    std::string date;  // YYYY-MM-DD
    std::string region;
    std::string product;
    int quantity = 0;
    double unit_price = 0;
    double total() const { return quantity * unit_price; }
};

namespace detail {
template <typename T>
std::optional<T> number(std::string_view s) {
    T v{};
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc{} || end != s.data() + s.size()) {
        return std::nullopt;
    }
    return v;
}
} // namespace detail

inline std::optional<Sale> parse_sale(std::string_view line) {
    // views::split yields subranges; turn each into a string_view, then into a vector.
    auto fields = line | std::views::split(',') |
                  std::views::transform([](auto &&f) { return std::string_view(f.begin(), f.end()); }) |
                  std::ranges::to<std::vector>();
    if (fields.size() != 5) {
        return std::nullopt;
    }
    auto qty = detail::number<int>(fields[3]);
    auto price = detail::number<double>(fields[4]);
    if (!qty || !price || *qty < 0 || *price < 0) {
        return std::nullopt;
    }
    return Sale{std::string(fields[0]), std::string(fields[1]), std::string(fields[2]), *qty, *price};
}

// Parses every non-empty line after the header; malformed lines are skipped and counted.
inline std::pair<std::vector<Sale>, std::size_t> parse_sales(std::string_view csv) {
    std::size_t bad = 0;
    auto lines = csv | std::views::split('\n') |
                 std::views::transform([](auto &&l) { return std::string_view(l.begin(), l.end()); }) |
                 std::views::drop(1) |  // the header
                 std::views::filter([](std::string_view l) { return !l.empty(); });
    std::vector<Sale> sales;
    for (std::string_view l : lines) {
        if (auto s = parse_sale(l)) {
            sales.push_back(std::move(*s));
        } else {
            ++bad;  // a lambda could not do this inside the filter: views may be evaluated more than once
        }
    }
    return {std::move(sales), bad};
}

// Totals grouped by any key: sort by the key, group equal neighbours with
// views::chunk_by, and fold each group. `key` is a projection: a lambda, or a
// pointer to member such as &Sale::region.
template <typename Key>
std::vector<std::pair<std::string, double>> totals_by(std::vector<Sale> sales, Key key) {
    std::ranges::sort(sales, {}, key);
    auto same_key = [&](const Sale &a, const Sale &b) { return std::invoke(key, a) == std::invoke(key, b); };
    return sales | std::views::chunk_by(same_key) | std::views::transform([&](auto &&group) {
               double sum = std::ranges::fold_left(group | std::views::transform(&Sale::total), 0.0, std::plus<>{});
               return std::pair{std::string(std::invoke(key, *group.begin())), sum};
           }) |
           std::ranges::to<std::vector>();
}

// Running total, in input order: a stateful (mutable) lambda in a view. Fine
// here because the view is traversed exactly once, by ranges::to.
inline std::vector<double> running_totals(const std::vector<Sale> &sales) {
    return sales | std::views::transform([sum = 0.0](const Sale &s) mutable { return sum += s.total(); }) |
           std::ranges::to<std::vector>();
}

// Day-over-day change of a series: views::pairwise_transform (C++23).
inline std::vector<double> changes(const std::vector<double> &series) {
    return series | std::views::pairwise_transform([](double prev, double next) { return next - prev; }) |
           std::ranges::to<std::vector>();
}

// The n best-selling products by revenue, with their rank (views::enumerate).
inline std::vector<std::string> top_products(const std::vector<Sale> &sales, std::size_t n) {
    auto totals = totals_by(sales, &Sale::product);
    std::ranges::sort(totals, std::greater<>{}, &std::pair<std::string, double>::second);
    std::vector<std::string> out;
    for (auto [i, entry] : totals | std::views::take(n) | std::views::enumerate) {
        out.push_back(std::to_string(i + 1) + ". " + entry.first);
    }
    return out;
}

} // namespace flow
