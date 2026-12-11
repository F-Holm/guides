// sessions: removes the expired sessions from a list, and prints the rest.
#include <iostream>
#include <string>
#include <vector>

namespace {

struct Session {
    std::string user;
    int expires_at;
};

void remove_expired(std::vector<Session> &sessions, int now) {
    for (auto it = sessions.begin(); it != sessions.end(); ++it) {
        if (it->expires_at <= now) {
            sessions.erase(it);
        }
    }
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
