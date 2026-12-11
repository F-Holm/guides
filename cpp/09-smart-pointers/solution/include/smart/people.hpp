// Two versions of the same relationship, to show a reference cycle.
#pragma once

#include <memory>
#include <string>

namespace smart {

inline long people_alive = 0;

// LeakyPerson: partners own each other. Once a pair is linked, each keeps the
// other's count >= 1 forever: neither is ever destroyed (a leak).
struct LeakyPerson {
    explicit LeakyPerson(std::string n) : name(std::move(n)) { ++people_alive; }
    ~LeakyPerson() { --people_alive; }
    std::string name;
    std::shared_ptr<LeakyPerson> partner;
};

// Person: the link does not own (std::weak_ptr), so it does not keep the
// partner alive. Use lock() to get a temporary shared_ptr, if it still exists.
struct Person {
    explicit Person(std::string n) : name(std::move(n)) { ++people_alive; }
    ~Person() { --people_alive; }
    std::string name;
    std::weak_ptr<Person> partner;
};

inline void link(const std::shared_ptr<LeakyPerson> &a, const std::shared_ptr<LeakyPerson> &b) {
    a->partner = b;
    b->partner = a;
}
inline void link(const std::shared_ptr<Person> &a, const std::shared_ptr<Person> &b) {
    a->partner = b;
    b->partner = a;
}

// enable_shared_from_this: an object that must hand out shared_ptrs to itself
// (to register in a callback, a queue...). shared_from_this() shares the
// existing control block; std::shared_ptr<Job>(this) would create a second one,
// and the object would be deleted twice.
class Job : public std::enable_shared_from_this<Job> {
public:
    static std::shared_ptr<Job> create(std::string name) { return std::shared_ptr<Job>(new Job(std::move(name))); }
    std::shared_ptr<Job> self() { return shared_from_this(); }
    const std::string &name() const { return name_; }

private:
    explicit Job(std::string name) : name_(std::move(name)) {}  // private: only create() can make one
    std::string name_;
};

} // namespace smart
