// average [N...]: the sum and mean of some integers.
#include <cstdint>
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
    // FIX: int overflowed (4000000001 > INT_MAX): undefined behavior. A 64-bit
    // sum cannot overflow for fewer than 2^32 int values.
    std::int64_t sum = 0;
    for (int v : values) {
        sum += v;
    }
    std::cout << "sum " << sum << ", mean " << static_cast<double>(sum) / static_cast<double>(values.size()) << '\n';
}
