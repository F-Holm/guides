// team: adds users to a team and reports each addition.
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace {

struct User {
    std::string name;
    std::vector<std::string> roles;
};

} // namespace

int main() {
    std::vector<User> team;
    for (const char *name : {"ana", "bo"}) {
        User u{name, {"dev", "oncall"}};
        team.push_back(std::move(u));
        // FIX: `u` was moved from: its string and vector are valid but
        // unspecified (empty, in practice). Read the moved-to element.
        const User &added = team.back();
        std::cout << "added " << added.name << " with " << added.roles.size() << " roles\n";
    }
    std::cout << team.size() << " members\n";
}
