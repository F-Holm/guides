// greet [FIRST LAST]: greets a person by full name.
#include <iostream>
#include <string>
#include <string_view>

namespace {

std::string full_name(const std::string &first, const std::string &last) {
    return first + " " + last;
}

} // namespace

int main(int argc, char *argv[]) {
    const std::string first = argc > 2 ? argv[1] : "Augusta Ada";
    const std::string last = argc > 2 ? argv[2] : "King-Noel";
    std::string_view name = full_name(first, last);
    std::cout << "hello, " << name << '\n';
}
