// orders: totals the quantities of an order list, one "item quantity" per line.
//   orders            reads the built-in sample
//   orders FILE       reads FILE
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>

namespace {

const char *sample = "apple 3\npear 2\napple 4\nplum x2\npear 1\n";

int parse_quantity(const std::string &text) {
    return std::stoi(text);
}

std::map<std::string, int> totals(std::istream &in) {
    std::map<std::string, int> out;
    std::string item, quantity;
    while (in >> item >> quantity) {
        out[item] += parse_quantity(quantity);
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
    for (const auto &[item, total] : totals(*in)) {
        std::cout << item << ' ' << total << '\n';
    }
}
