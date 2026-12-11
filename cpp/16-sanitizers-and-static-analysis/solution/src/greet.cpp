// greet [FIRST LAST]: greets a person by full name.
#include <iostream>
#include <string>

namespace {

std::string full_name(const std::string &first, const std::string &last) {
    return first + " " + last;
}

} // namespace

int main(int argc, char *argv[]) {
    const std::string first = argc > 2 ? argv[1] : "Augusta Ada";
    const std::string last = argc > 2 ? argv[2] : "King-Noel";
    // FIX: a string_view does not own its characters. The std::string returned
    // by full_name() was a temporary, destroyed at the end of this statement,
    // so `name` pointed to freed memory. Keep the string itself.
    const std::string name = full_name(first, last);
    std::cout << "hello, " << name << '\n';
}
