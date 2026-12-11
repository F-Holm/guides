// average [N...]: the sum and mean of some integers.
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char *argv[]) {
    std::vector<int> values;
    for (int i = 1; i < argc; ++i) {
        values.push_back(std::stoi(argv[i]));
    }
    if (values.empty()) {
        values = {2'000'000'000, 2'000'000'000, 1};
    }
    int sum = 0;
    for (int v : values) {
        sum += v;
    }
    std::cout << "sum " << sum << ", mean " << static_cast<double>(sum) / static_cast<double>(values.size()) << '\n';
}
