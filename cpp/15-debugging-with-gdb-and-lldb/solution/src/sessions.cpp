// sessions: removes the expired sessions from a list, and prints the rest.
#include <iostream>
#include <string>
#include <vector>

namespace {

struct Session {
    std::string user;
    int expires_at;
};

// FIX: erase(it) invalidated `it`, and moved the next element into its place;
// the loop's ++it then skipped that element. (Had the last element expired,
// ++it would have stepped past end().) std::erase_if does it correctly.
void remove_expired(std::vector<Session> &sessions, int now) {
    std::erase_if(sessions, [now](const Session &s) { return s.expires_at <= now; });
}

} // namespace

int main() {
    std::vector<Session> sessions{
        {"ana", 50}, {"bo", 90}, {"cy", 120}, {"di", 30}, {"ed", 40}, {"flo", 200},
    };
    remove_expired(sessions, 100);
    for (const auto &s : sessions) {
        std::cout << s.user << " until " << s.expires_at << '\n';
    }
}
