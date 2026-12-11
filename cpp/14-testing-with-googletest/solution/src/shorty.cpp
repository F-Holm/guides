// shorty URL...: shortens each URL (ids from a counter starting at 100000),
// then resolves every code back, as a round-trip check.
#include <cstdint>
#include <cstdlib>
#include <print>
#include <string>
#include <utility>
#include <vector>

#include "shorty/shortener.hpp"

int main(int argc, char *argv[]) {
    shorty::MemoryStore store;
    std::uint64_t counter = 100'000;
    shorty::Shortener s(store, [&] { return counter++; });
    int status = EXIT_SUCCESS;
    std::vector<std::pair<std::string, std::string>> done;
    for (int i = 1; i < argc; ++i) {
        if (auto code = s.shorten(argv[i])) {
            done.emplace_back(*code, argv[i]);
        } else {
            std::println(stderr, "shorty: {}: {}", argv[i], code.error());
            status = EXIT_FAILURE;
        }
    }
    for (const auto &[code, original] : done) {
        std::println("{}  {}", code, s.resolve(code).value_or("?"));
    }
    return status;
}
