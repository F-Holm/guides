// The chat's shared state and rules: users, rooms, commands. No I/O here:
// a Member is anything that has a name and can be handed a line to send.
#pragma once

#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>

namespace chat {

class Member {
public:
    virtual ~Member() = default;
    virtual const std::string &name() const = 0;
    // Queues one line (without '\n') for this member. Must not block, and must
    // not call back into the Hub: the Hub calls it while holding its lock.
    virtual void deliver(std::string line) = 0;
};

enum class Action { keep, quit };

class Hub {
public:
    inline static const std::string lobby = "#lobby";

    // Adds the member and puts it in the lobby. false if the name is taken.
    bool login(const std::shared_ptr<Member> &m);
    void logout(const Member &m);
    // One line from a member: a message for its room, or a /command.
    Action handle(Member &m, std::string_view line);
    // A line for everyone (server notices).
    void announce(const std::string &line);

    std::size_t users() const;

private:
    void say_to_room(const std::string &room, const std::string &line);  // mutex_ held
    void leave_room(const std::string &name);                             // mutex_ held

    mutable std::mutex mutex_;
    std::map<std::string, std::weak_ptr<Member>, std::less<>> members_;  // weak: sessions own themselves
    std::map<std::string, std::set<std::string>, std::less<>> rooms_;    // room -> names
    std::map<std::string, std::string, std::less<>> room_of_;            // name -> room
};

bool valid_room(std::string_view room);  // "#" then 1 to 32 of [a-z0-9-]

} // namespace chat
