// meter: averages a few readings, ignoring negative ones.
#include <iostream>
#include <vector>

namespace {

class Meter {
public:
    Meter() : sum_(0) {}

    void add(double reading) {
        if (reading < 0) {
            return;
        }
        sum_ += reading;
        ++count_;
    }

    double mean() const { return count_ == 0 ? 0 : sum_ / count_; }
    int count() const { return count_; }

private:
    double sum_;
    int count_;
};

} // namespace

int main() {
    Meter m;
    for (double r : {12.5, -1.0, 7.5}) {
        m.add(r);
    }
    std::cout << m.count() << " readings, mean " << m.mean() << '\n';
}
