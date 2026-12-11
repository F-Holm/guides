// stats: the mean of a few series, using one function template for every
// element type.
#include <iostream>
#include <vector>

namespace {

// FIX: the result had type T, so mean<int> and mean<long> used integer
// division and truncated. The mean of any numbers is a double.
template <typename T>
double mean(const std::vector<T> &values) {
    double sum = 0;
    for (const T &v : values) {
        sum += static_cast<double>(v);
    }
    return sum / static_cast<double>(values.size());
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
