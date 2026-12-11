// import [RECORD...]: parses "name:quantity" records; bad records are skipped.
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Record {
    std::string name;
    int quantity;
};

Record *parse(const std::string &text) {
    auto *r = new Record;
    const auto colon = text.find(':');
    r->name = text.substr(0, colon);
    r->quantity = std::stoi(text.substr(colon + 1));  // throws on a bad number
    return r;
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
            Record *r = parse(text);
            total += r->quantity;
            delete r;
        } catch (const std::exception &e) {
            std::cerr << "import: skipping '" << text << "'\n";
        }
    }
    std::cout << "total " << total << '\n';
}
