// smartdemo: ownership, reference counts and weak references, step by step.
#include <cstdio>
#include <memory>
#include <print>
#include <string>
#include <vector>

#include "smart/cache.hpp"
#include "smart/people.hpp"
#include "smart/signal.hpp"

using namespace smart;

int main() {
    std::println("== unique_ptr: one owner");
    {
        auto p = std::make_unique<std::string>("hello");
        std::unique_ptr<std::string> q = std::move(p);  // a transfer; copying does not compile
        std::println("p is {}, q holds \"{}\"", p ? "set" : "empty", *q);
        std::println("sizeof(unique_ptr<string>) = {}, sizeof(shared_ptr<string>) = {}", sizeof(q),
                     sizeof(std::shared_ptr<std::string>));
    }

    std::println("== shared_ptr: counted owners");
    {
        auto a = std::make_shared<std::string>("shared");
        std::println("after make_shared:   use_count {}", a.use_count());
        {
            auto b = a;
            std::vector<std::shared_ptr<std::string>> v{a, a};
            std::println("with b and v[0..1]:  use_count {}", a.use_count());
        }
        std::weak_ptr<std::string> w = a;
        std::println("b and v gone, +weak: use_count {}, expired {}", a.use_count(), w.expired());
        a.reset();
        std::println("after a.reset():     expired {}, lock() {}", w.expired(), w.lock() ? "set" : "empty");
    }

    std::println("== reference cycle");
    {
        auto romeo = std::make_shared<LeakyPerson>("Romeo");
        auto juliet = std::make_shared<LeakyPerson>("Juliet");
        link(romeo, juliet);
    }
    std::println("shared_ptr partners, out of scope: {} people alive (leaked)", people_alive);
    {
        auto romeo = std::make_shared<Person>("Romeo");
        auto juliet = std::make_shared<Person>("Juliet");
        link(romeo, juliet);
        if (auto p = romeo->partner.lock()) {
            std::println("weak_ptr partner of {}: {}", romeo->name, p->name);
        }
    }
    std::println("weak_ptr partners, out of scope: {} people alive (the 2 leaked above)", people_alive);

    std::println("== enable_shared_from_this");
    {
        auto job = Job::create("backup");
        auto again = job->self();
        std::println("{}: use_count {} (one control block)", again->name(), job.use_count());
    }

    std::println("== a cache of weak_ptr");
    {
        Cache<int, std::string> cache([](const int &id) { return std::make_shared<std::string>("asset #" + std::to_string(id)); });
        auto x = cache.get(1);
        auto y = cache.get(1);  // a hit: the same object
        std::println("same object: {}, loads {}, hits {}", x == y, cache.loads(), cache.hits());
        x.reset();
        y.reset();
        auto z = cache.get(1);  // expired: loaded again
        std::println("after all users dropped it: loads {}, hits {}", cache.loads(), cache.hits());
    }

    std::println("== a signal with weak subscribers");
    {
        Signal<int> progress;
        auto log = progress.subscribe([](int pct) { std::println("  log: {}%", pct); });
        std::size_t called = 0;
        {
            auto bar = progress.subscribe([](int pct) { std::println("  bar: {}%", pct); });
            called = progress.emit(50);
        }
        std::println("emit(50) called {}", called);
        std::println("emit(100) called {}", progress.emit(100));
    }
    return 0;
}
