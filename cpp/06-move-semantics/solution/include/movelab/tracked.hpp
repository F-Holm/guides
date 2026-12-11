// Tracked: a value type that counts how it is copied, moved and destroyed.
// BasicTracked<false> has a move constructor that is NOT noexcept, to show how
// containers react to that.
#pragma once

#include <stdexcept>
#include <string>
#include <utility>

namespace movelab {

struct Counters {
    long copies = 0;     // copy constructions + copy assignments
    long moves = 0;      // move constructions + move assignments
    long destroyed = 0;
    long live = 0;       // objects currently alive
    long copy_budget = -1;  // >= 0: throw std::runtime_error once that many copies are done
    void reset() { *this = Counters{}; }
};

inline Counters counters;  // one global set, reset by each experiment

template <bool NoexceptMove>
class BasicTracked {
public:
    explicit BasicTracked(std::string value = "") : value_(std::move(value)) { ++counters.live; }
    ~BasicTracked() {
        ++counters.destroyed;
        --counters.live;
    }

    BasicTracked(const BasicTracked &other) : value_(other.value_) {
        count_copy();
        ++counters.live;
    }
    BasicTracked(BasicTracked &&other) noexcept(NoexceptMove) : value_(std::move(other.value_)) {
        ++counters.moves;
        ++counters.live;
    }
    BasicTracked &operator=(const BasicTracked &other) {
        count_copy();
        value_ = other.value_;
        return *this;
    }
    BasicTracked &operator=(BasicTracked &&other) noexcept(NoexceptMove) {
        ++counters.moves;
        value_ = std::move(other.value_);
        return *this;
    }

    const std::string &value() const { return value_; }

private:
    static void count_copy() {
        if (counters.copy_budget == 0) {
            throw std::runtime_error("copy failed (simulated)");
        }
        if (counters.copy_budget > 0) {
            --counters.copy_budget;
        }
        ++counters.copies;
    }

    std::string value_;
};

using Tracked = BasicTracked<true>;
using ThrowingMoveTracked = BasicTracked<false>;

} // namespace movelab
