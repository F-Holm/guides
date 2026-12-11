// ledger: records three deposits, then prints the balance. A mutex makes
// the ledger safe to use from several threads.
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

#ifdef __linux__
#include <sys/prctl.h>
#endif

namespace {

class Ledger {
public:
    void deposit(const std::string &who, int amount) {
        std::lock_guard lock(mutex_);
        entries_.push_back({who, amount});
        if (entries_.size() % 3 == 0) {
            audit();
        }
    }

    int balance() const {
        std::lock_guard lock(mutex_);
        int sum = 0;
        for (const auto &e : entries_) {
            sum += e.amount;
        }
        return sum;
    }

private:
    struct Entry {
        std::string who;
        int amount;
    };

    void audit() {
        std::cerr << "audit: balance " << balance() << '\n';
    }

    mutable std::mutex mutex_;
    std::vector<Entry> entries_;
};

} // namespace

int main() {
#ifdef __linux__
    // For the exercise: allow any process of this user to attach a debugger,
    // even when Yama's ptrace_scope is 1 (only parents may trace by default).
    prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY);
#endif
    Ledger ledger;
    ledger.deposit("ana", 100);
    ledger.deposit("bo", 50);
    ledger.deposit("ana", 25);
    std::cout << "balance " << ledger.balance() << '\n';
}
