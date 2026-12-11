// podium [SCORE...]: the three best scores, best first.
#include <algorithm>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char *argv[]) {
    std::vector<int> scores(static_cast<std::size_t>(argc - 1));
    for (int i = 1; i < argc; ++i) {
        scores[static_cast<std::size_t>(i - 1)] = std::stoi(argv[i]);
    }
    if (scores.empty()) {
        scores = {71, 93};
    }
    std::ranges::sort(scores, std::greater<>{});
    // FIX: with fewer than three scores, scores[place] read past the end.
    for (std::size_t place = 0; place < std::min<std::size_t>(3, scores.size()); ++place) {
        std::cout << place + 1 << ". " << scores[place] << '\n';
    }
}
