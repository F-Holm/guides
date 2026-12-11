// convert <value> <from> <to>
//   lengths: m km mi ft     temperatures: C F K
#include <charconv>
#include <cstdlib>
#include <print>
#include <string_view>

#include "units.hpp"

namespace {

int usage() {
    std::println(stderr, "usage: convert <value> <from> <to>\n"
                         "  lengths: m km mi ft    temperatures: C F K");
    return EXIT_FAILURE;
}

} // namespace

int main(int argc, char *argv[]) {
    if (argc != 4) {
        return usage();
    }
    std::string_view text = argv[1];
    double value = 0;
    auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || end != text.data() + text.size()) {
        std::println(stderr, "convert: not a number: {}", text);
        return EXIT_FAILURE;
    }

    if (auto from = units::parse_length(argv[2])) {
        auto to = units::parse_length(argv[3]);
        if (!to) {
            std::println(stderr, "convert: cannot convert {} to {}", argv[2], argv[3]);
            return EXIT_FAILURE;
        }
        std::println("{:.6g} {}", units::convert(value, *from, *to), units::symbol(*to));
    } else if (auto tfrom = units::parse_temperature(argv[2])) {
        auto tto = units::parse_temperature(argv[3]);
        if (!tto) {
            std::println(stderr, "convert: cannot convert {} to {}", argv[2], argv[3]);
            return EXIT_FAILURE;
        }
        std::println("{:.6g} {}", units::convert(value, *tfrom, *tto), units::symbol(*tto));
    } else {
        std::println(stderr, "convert: unknown unit: {}", argv[2]);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
