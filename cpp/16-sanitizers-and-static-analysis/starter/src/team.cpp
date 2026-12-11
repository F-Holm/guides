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
        std::cout << "added " << u.name << " with " << u.roles.size() << " roles\n";
    }
    std::cout << team.size() << " members\n";
}
