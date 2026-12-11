// movavg [-w 3|5|10]: moving average of the numbers read from stdin.
// The window size is a template argument (RingBuffer<double, W>): the runtime
// choice is dispatched to one of three instantiations, compiled separately.
#include <charconv>
#include <cstdlib>
#include <iostream>
#include <print>
#include <string>
#include <string_view>

#include "tmpl/algorithms.hpp"
#include "tmpl/ring_buffer.hpp"

namespace {

template <std::size_t W>
int run() {
    tmpl::RingBuffer<double, W> window;
    std::string word;
    while (std::cin >> word) {
        double x = 0;
        auto [end, ec] = std::from_chars(word.data(), word.data() + word.size(), x);
        if (ec != std::errc{} || end != word.data() + word.size()) {
            std::println(stderr, "movavg: not a number: {}", word);
            return EXIT_FAILURE;
        }
        window.push(x);
        auto [lo, hi] = *tmpl::min_max(window);
        std::println("{:>10.3f}  avg({}) {:>10.3f}  min {:>10.3f}  max {:>10.3f}", x, window.size(), *tmpl::mean(window), lo, hi);
    }
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char *argv[]) {
    std::string_view w = argc == 3 && std::string_view(argv[1]) == "-w" ? argv[2] : (argc == 1 ? "3" : "");
    if (w == "3") return run<3>();
    if (w == "5") return run<5>();
    if (w == "10") return run<10>();
    std::println(stderr, "usage: movavg [-w 3|5|10] < numbers");
    return EXIT_FAILURE;
}
