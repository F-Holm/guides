// sales [FILE]: a report from a sales CSV (stdin when FILE is missing).
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <print>
#include <ranges>
#include <string>

#include "flow/sales.hpp"

int main(int argc, char *argv[]) {
    if (argc > 2) {
        std::println(stderr, "usage: sales [FILE]");
        return EXIT_FAILURE;
    }
    std::ifstream file;
    if (argc == 2) {
        file.open(argv[1]);
        if (!file) {
            std::println(stderr, "sales: cannot open {}", argv[1]);
            return EXIT_FAILURE;
        }
    }
    std::istream &in = argc == 2 ? file : std::cin;
    std::string csv(std::istreambuf_iterator<char>(in), {});

    auto [sales, bad] = flow::parse_sales(csv);
    std::println("{} sales, {} malformed lines", sales.size(), bad);

    std::println("by region:");
    for (const auto &[region, total] : flow::totals_by(sales, &flow::Sale::region)) {
        std::println("  {:<8} {:>10.2f}", region, total);
    }

    // A lambda as the key: the month, "YYYY-MM", is a prefix of the date.
    auto month = [](const flow::Sale &s) { return std::string_view(s.date).substr(0, 7); };
    std::println("by month:");
    for (const auto &[m, total] : flow::totals_by(sales, month)) {
        std::println("  {}  {:>10.2f}", m, total);
    }

    auto daily = flow::totals_by(sales, &flow::Sale::date);
    auto values = daily | std::views::values | std::ranges::to<std::vector>();
    auto deltas = flow::changes(values);
    std::println("daily:");
    for (std::size_t i = 0; i < daily.size(); ++i) {
        if (i == 0) {
            std::println("  {}  {:>10.2f}", daily[i].first, daily[i].second);
        } else {
            std::println("  {}  {:>10.2f}  {:>+10.2f}", daily[i].first, daily[i].second, deltas[i - 1]);
        }
    }

    std::println("top products: {}", flow::top_products(sales, 3));
    if (!sales.empty()) {
        std::println("running total: {:.2f}", flow::running_totals(sales).back());
    }
    return EXIT_SUCCESS;
}
