// stats: the mean of a few series, using one function template for every
// element type.
#include <iostream>
#include <vector>

namespace {

template <typename T>
T mean(const std::vector<T> &values) {
    T sum{};
    for (const T &v : values) {
        sum += v;
    }
    return sum / static_cast<T>(values.size());
}

} // namespace

int main() {
    std::vector<double> temps{20.5, 22.0, 19.5, 21.0};
    std::vector<int> ages{30, 41, 25, 38};
    std::vector<long> sizes{1000, 2001};
    std::cout << "mean temperature " << mean(temps) << '\n';
    std::cout << "mean age " << mean(ages) << '\n';
    std::cout << "mean size " << mean(sizes) << '\n';
}
