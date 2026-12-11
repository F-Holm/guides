#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <print>
#include <string>
#include <system_error>
#include <unistd.h>
#include <vector>

#include "smart/c_handles.hpp"
#include "smart/cache.hpp"
#include "smart/people.hpp"
#include "smart/signal.hpp"
#include "smart/tree.hpp"

using namespace smart;

namespace {
int failures = 0;
void check(bool ok, const char *what, int line) {
    if (!ok) {
        std::println(stderr, "FAIL line {}: {}", line, what);
        ++failures;
    }
}
#define CHECK(expr) check(static_cast<bool>(expr), #expr, __LINE__)

void tree() {
    {
        auto root = build_tree({"src/main.cpp", "src/util/str.cpp", "./README.md", "src/main.cpp", "/docs//guide.md"});
        CHECK(root->count() == 8);  // / src main.cpp util str.cpp README.md docs guide.md
        const Node *str = root->find("str.cpp");
        CHECK(str && str->path() == "/src/util/str.cpp" && str->parent()->name() == "util");
        CHECK(root->find("nope") == nullptr);
        CHECK(Node::live() == 8);

        std::unique_ptr<Node> util = root->find("src") ? const_cast<Node *>(root->find("src"))->detach("util") : nullptr;
        CHECK(util && util->parent() == nullptr && util->path() == "util" && util->count() == 2);
        CHECK(root->count() == 6 && Node::live() == 8);  // moved, not freed
        util.reset();
        CHECK(Node::live() == 6);
        CHECK(render(*root) == "/\n├── README.md\n├── docs\n│   └── guide.md\n└── src\n    └── main.cpp\n");
    }
    CHECK(Node::live() == 0);  // destroying the root freed every node
}

void people() {
    long before = people_alive;
    {
        auto a = std::make_shared<Person>("a");
        auto b = std::make_shared<Person>("b");
        link(a, b);
        CHECK(a.use_count() == 1 && b->partner.lock() == a);
        a.reset();
        CHECK(b->partner.expired());
    }
    CHECK(people_alive == before);
    {
        auto a = std::make_shared<LeakyPerson>("a");
        auto b = std::make_shared<LeakyPerson>("b");
        link(a, b);
        CHECK(a.use_count() == 2);
        a->partner.reset();  // break the cycle by hand before leaving the scope
    }
    CHECK(people_alive == before);

    auto job = Job::create("j");
    CHECK(job->self() == job);  // (inside this expression, the temporary self() makes use_count 2)
    CHECK(job.use_count() == 1);
    Job *raw = job.get();
    job.reset();
    (void)raw;  // dangling now: never use it
}

void cache() {
    int constructed = 0;
    Cache<std::string, int> c([&](const std::string &k) {
        ++constructed;
        return std::make_shared<int>(static_cast<int>(k.size()));
    });
    auto a = c.get("abc");
    auto b = c.get("abc");
    CHECK(a == b && *a == 3 && c.loads() == 1 && c.hits() == 1);
    auto d = c.get("de");
    a.reset();
    CHECK(c.size() == 2 && c.purge() == 0);  // b still holds "abc"
    b.reset();
    CHECK(c.purge() == 1 && c.size() == 1);
    CHECK(*c.get("abc") == 3 && constructed == 3);
}

void signal() {
    Signal<const std::string &> s;
    std::vector<std::string> got;
    auto keep = s.subscribe([&](const std::string &m) { got.push_back("keep:" + m); });
    {
        auto temp = s.subscribe([&](const std::string &m) { got.push_back("temp:" + m); });
        CHECK(s.emit("1") == 2);
    }
    CHECK(s.emit("2") == 1);
    keep.reset();
    CHECK(s.emit("3") == 0);
    CHECK((got == std::vector<std::string>{"keep:1", "temp:1", "keep:2"}));
}

void c_handles() {
    auto path = std::filesystem::temp_directory_path() / ("smart-test-" + std::to_string(::getpid()));
    {
        FilePtr f = open_file(path.string(), "w");
        CHECK(std::fputs("hello\n", f.get()) >= 0);
    }  // fclose here: the data is flushed
    {
        FilePtr f = open_file(path.string(), "r");
        char buf[16] = {};
        CHECK(std::fgets(buf, sizeof buf, f.get()) && std::strcmp(buf, "hello\n") == 0);
    }
    std::filesystem::remove(path);
    bool threw = false;
    try {
        open_file(path.string(), "r");
    } catch (const std::system_error &e) {
        threw = e.code() == std::errc::no_such_file_or_directory;
    }
    CHECK(threw);

    CPtr<char> copy(::strdup("from malloc"));
    CHECK(copy && std::strcmp(copy.get(), "from malloc") == 0);  // freed with free(), not delete
}

} // namespace

int main() {
    tree();
    people();
    cache();
    signal();
    c_handles();
    if (failures == 0) {
        std::println("test_smart: all checks passed");
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
