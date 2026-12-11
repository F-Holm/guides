// wcmap FILE...: lines, words and bytes of each file, like wc, reading through
// memory mappings (raii::MappedFile).
#include <cctype>
#include <cstdlib>
#include <print>
#include <system_error>

#include "raii/mapped_file.hpp"

namespace {

struct Counts {
    std::size_t lines = 0, words = 0, bytes = 0;
};

Counts count(std::string_view text) {
    Counts c;
    c.bytes = text.size();
    bool in_word = false;
    for (char ch : text) {
        if (ch == '\n') {
            ++c.lines;
        }
        bool space = std::isspace(static_cast<unsigned char>(ch)) != 0;
        if (!space && !in_word) {
            ++c.words;
        }
        in_word = !space;
    }
    return c;
}

} // namespace

int main(int argc, char *argv[]) {
    if (argc < 2) {
        std::println(stderr, "usage: wcmap FILE...");
        return EXIT_FAILURE;
    }
    int status = EXIT_SUCCESS;
    Counts total;
    for (int i = 1; i < argc; ++i) {
        try {
            raii::MappedFile file(argv[i]);  // unmapped at the end of each iteration
            Counts c = count(file.view());
            std::println("{:7} {:7} {:7} {}", c.lines, c.words, c.bytes, argv[i]);
            total.lines += c.lines;
            total.words += c.words;
            total.bytes += c.bytes;
        } catch (const std::system_error &e) {
            std::println(stderr, "wcmap: {}", e.what());  // e.g. "/nope: No such file or directory"
            status = EXIT_FAILURE;
        }
    }
    if (argc > 2) {
        std::println("{:7} {:7} {:7} total", total.lines, total.words, total.bytes);
    }
    return status;
}
