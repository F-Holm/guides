// pathtree [--find NAME]: reads paths (one per line, like `find` or `git ls-files`
// output) from stdin and prints them as a tree, or the full path of the first
// node called NAME.
#include <cstdlib>
#include <iostream>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "smart/tree.hpp"

int main(int argc, char *argv[]) {
    std::string_view find;
    if (argc == 3 && std::string_view(argv[1]) == "--find") {
        find = argv[2];
    } else if (argc != 1) {
        std::println(stderr, "usage: pathtree [--find NAME] < paths");
        return EXIT_FAILURE;
    }
    std::vector<std::string> paths;
    for (std::string line; std::getline(std::cin, line);) {
        paths.push_back(line);
    }
    std::unique_ptr<smart::Node> root = smart::build_tree(paths);
    if (find.empty()) {
        std::print("{}", smart::render(*root));
        std::println("{} nodes", root->count() - 1);
        return EXIT_SUCCESS;
    }
    if (const smart::Node *n = root->find(find)) {
        std::println("{}", n->path());
        return EXIT_SUCCESS;
    }
    std::println(stderr, "pathtree: {} not found", find);
    return EXIT_FAILURE;
}
