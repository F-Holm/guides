// import [RECORD...]: parses "name:quantity" records; bad records are skipped.
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Record {
    std::string name;
    int quantity = 0;
};

// FIX: when std::stoi threw, the Record allocated with `new` was never deleted.
// There is no reason for a heap allocation at all: return the value.
// (If one were needed: std::make_unique, which frees it during unwinding.)
Record parse(const std::string &text) {
    const auto colon = text.find(':');
    return Record{text.substr(0, colon), std::stoi(text.substr(colon + 1))};  // throws on a bad number
}

} // namespace

int main(int argc, char *argv[]) {
    std::vector<std::string> input(argv + 1, argv + argc);
    if (input.empty()) {
        input = {"bolts:40", "nuts:abc", "washers:25"};
    }
    int total = 0;
    for (const std::string &text : input) {
        try {
            total += parse(text).quantity;
        } catch (const std::exception &e) {
            std::cerr << "import: skipping '" << text << "'\n";
        }
    }
    std::cout << "total " << total << '\n';
}
