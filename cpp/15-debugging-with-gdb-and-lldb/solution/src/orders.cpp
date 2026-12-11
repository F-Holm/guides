// orders: totals the quantities of an order list, one "item quantity" per line.
//   orders            reads the built-in sample
//   orders FILE       reads FILE
#include <charconv>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>

namespace {

const char *sample = "apple 3\npear 2\napple 4\nplum x2\npear 1\n";

// FIX: std::stoi throws std::invalid_argument for "x2", and nothing caught it.
// Bad input is expected here, so report it as a value instead.
std::optional<int> parse_quantity(const std::string &text) {
    int value = 0;
    auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || end != text.data() + text.size()) {
        return std::nullopt;
    }
    return value;
}

std::map<std::string, int> totals(std::istream &in, int &errors) {
    std::map<std::string, int> out;
    std::string item, quantity;
    int line = 0;
    while (in >> item >> quantity) {
        ++line;
        if (auto q = parse_quantity(quantity)) {
            out[item] += *q;
        } else {
            std::cerr << "orders: line " << line << ": bad quantity '" << quantity << "'\n";
            ++errors;
        }
    }
    return out;
}

} // namespace

int main(int argc, char *argv[]) {
    std::ifstream file;
    std::istringstream builtin(sample);
    std::istream *in = &builtin;
    if (argc > 1) {
        file.open(argv[1]);
        in = &file;
    }
    int errors = 0;
    for (const auto &[item, total] : totals(*in, errors)) {
        std::cout << item << ' ' << total << '\n';
    }
    return errors == 0 ? 0 : 1;
}
