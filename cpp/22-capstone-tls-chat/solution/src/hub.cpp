#include "chat/hub.hpp"

#include <algorithm>
#include <cctype>

namespace chat {

namespace {

constexpr std::size_t max_message = 1000;

// "/msg bob hi there" -> ("/msg", "bob hi there")
std::pair<std::string_view, std::string_view> split(std::string_view s) {
    const auto sp = s.find(' ');
    if (sp == std::string_view::npos) {
        return {s, {}};
    }
    std::string_view rest = s.substr(sp + 1);
    rest.remove_prefix(std::min(rest.find_first_not_of(' '), rest.size()));
    return {s.substr(0, sp), rest};
}

} // namespace

bool valid_room(std::string_view room) {
    return room.size() >= 2 && room.size() <= 33 && room[0] == '#' &&
           std::ranges::all_of(room.substr(1), [](char c) {
               return std::islower(static_cast<unsigned char>(c)) || std::isdigit(static_cast<unsigned char>(c)) || c == '-';
           });
}

void Hub::say_to_room(const std::string &room, const std::string &line) {
    const auto it = rooms_.find(room);
    if (it == rooms_.end()) {
        return;
    }
    for (const auto &name : it->second) {
        if (const auto m = members_[name].lock()) {
            m->deliver(line);
        }
    }
}

void Hub::leave_room(const std::string &name) {
    const auto it = room_of_.find(name);
    if (it == room_of_.end()) {
        return;
    }
    const std::string room = it->second;
    room_of_.erase(it);
    auto &names = rooms_[room];
    names.erase(name);
    if (names.empty()) {
        rooms_.erase(room);
    } else {
        say_to_room(room, "* " + name + " left " + room);
    }
}

bool Hub::login(const std::shared_ptr<Member> &m) {
    const std::scoped_lock lock(mutex_);
    const std::string &name = m->name();
    if (const auto it = members_.find(name); it != members_.end() && !it->second.expired()) {
        return false;
    }
    say_to_room(lobby, "* " + name + " joined " + lobby);  // before joining: the newcomer gets a welcome instead
    members_[name] = m;
    room_of_[name] = lobby;
    rooms_[lobby].insert(name);
    return true;
}

void Hub::logout(const Member &m) {
    const std::scoped_lock lock(mutex_);
    const auto it = members_.find(m.name());
    if (it == members_.end()) {
        return;
    }
    // Only the member that logged in may log out: a refused duplicate must not
    // remove the original.
    if (const auto current = it->second.lock(); current && current.get() != &m) {
        return;
    }
    leave_room(m.name());
    members_.erase(it);
}

void Hub::announce(const std::string &line) {
    const std::scoped_lock lock(mutex_);
    for (const auto &[name, weak] : members_) {
        if (const auto m = weak.lock()) {
            m->deliver(line);
        }
    }
}

std::size_t Hub::users() const {
    const std::scoped_lock lock(mutex_);
    return members_.size();
}

Action Hub::handle(Member &m, std::string_view line) {
    const std::scoped_lock lock(mutex_);
    const std::string &me = m.name();
    if (line.empty()) {
        return Action::keep;
    }
    if (line.size() > max_message) {
        m.deliver("! message too long (" + std::to_string(max_message) + " characters at most)");
        return Action::keep;
    }
    if (!line.starts_with('/')) {
        say_to_room(room_of_[me], "<" + me + "> " + std::string(line));
        return Action::keep;
    }
    const auto [command, args] = split(line);
    if (command == "/quit") {
        m.deliver("* bye");
        return Action::quit;
    }
    if (command == "/join") {
        const std::string room(args);
        if (!valid_room(room)) {
            m.deliver("! usage: /join #room (lowercase letters, digits, '-')");
        } else if (room_of_[me] == room) {
            m.deliver("! you are already in " + room);
        } else {
            leave_room(me);
            room_of_[me] = room;
            rooms_[room].insert(me);
            say_to_room(room, "* " + me + " joined " + room);
        }
        return Action::keep;
    }
    if (command == "/who") {
        std::string text = "* in " + room_of_[me] + ":";
        for (const auto &name : rooms_[room_of_[me]]) {
            text += " " + name;
        }
        m.deliver(text);
        return Action::keep;
    }
    if (command == "/rooms") {
        std::string text = "* rooms:";
        for (const auto &[room, names] : rooms_) {
            text += " " + room + "(" + std::to_string(names.size()) + ")";
        }
        m.deliver(text);
        return Action::keep;
    }
    if (command == "/msg") {
        const auto [to, text] = split(args);
        const auto it = members_.find(to);
        const auto target = it == members_.end() ? nullptr : it->second.lock();
        if (to.empty() || text.empty()) {
            m.deliver("! usage: /msg user text");
        } else if (!target) {
            m.deliver("! no such user: " + std::string(to));
        } else {
            target->deliver("[private] <" + me + "> " + std::string(text));
            if (target.get() != &m) {
                m.deliver("[private to " + std::string(to) + "] " + std::string(text));
            }
        }
        return Action::keep;
    }
    m.deliver("! unknown command " + std::string(command) + " (try /join /who /rooms /msg /quit)");
    return Action::keep;
}

} // namespace chat
