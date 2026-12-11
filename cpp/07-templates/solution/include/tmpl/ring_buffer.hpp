// RingBuffer<T, N>: a fixed-capacity circular buffer. When full, push() overwrites
// the oldest element. Everything is constexpr, so it also works at compile time
// (see the static_asserts in tests/test_templates.cpp).
#pragma once

#include <array>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <stdexcept>

namespace tmpl {

template <typename T, std::size_t N>
    requires(N > 0)  // a constraint on a non-type parameter: RingBuffer<int, 0> does not compile
class RingBuffer {
public:
    using value_type = T;

    constexpr RingBuffer() = default;

    // RingBuffer<int, 3> rb{1, 2, 3}; with the deduction guide below: RingBuffer rb{1, 2, 3};
    template <typename... U>
        requires(sizeof...(U) <= N && (std::convertible_to<U, T> && ...))
    constexpr RingBuffer(U... values) {
        (push(static_cast<T>(values)), ...);  // a fold expression over the comma operator
    }

    constexpr void push(const T &value) {
        data_[(head_ + size_) % N] = value;
        if (size_ < N) {
            ++size_;
        } else {
            head_ = (head_ + 1) % N;  // overwrote the oldest
        }
    }

    constexpr T pop() {
        if (size_ == 0) {
            throw std::out_of_range("RingBuffer::pop on an empty buffer");  // not a constant expression: compile error if reached at compile time
        }
        T value = data_[head_];
        head_ = (head_ + 1) % N;
        --size_;
        return value;
    }

    constexpr const T &operator[](std::size_t i) const { return data_[(head_ + i) % N]; }  // 0 = oldest
    constexpr const T &front() const { return (*this)[0]; }
    constexpr const T &back() const { return (*this)[size_ - 1]; }
    constexpr std::size_t size() const { return size_; }
    constexpr bool empty() const { return size_ == 0; }
    constexpr bool full() const { return size_ == N; }
    static constexpr std::size_t capacity() { return N; }

    // A forward iterator, from the oldest element to the newest: enough for
    // range-for and for std::ranges algorithms.
    class iterator {
    public:
        using value_type = T;
        using difference_type = std::ptrdiff_t;
        constexpr iterator() = default;
        constexpr iterator(const RingBuffer *rb, std::size_t i) : rb_(rb), i_(i) {}
        constexpr const T &operator*() const { return (*rb_)[i_]; }
        constexpr iterator &operator++() {
            ++i_;
            return *this;
        }
        constexpr iterator operator++(int) {
            iterator old = *this;
            ++i_;
            return old;
        }
        constexpr bool operator==(const iterator &) const = default;

    private:
        const RingBuffer *rb_ = nullptr;
        std::size_t i_ = 0;
    };
    static_assert(std::forward_iterator<iterator>);

    constexpr iterator begin() const { return {this, 0}; }
    constexpr iterator end() const { return {this, size_}; }

private:
    std::array<T, N> data_{};
    std::size_t head_ = 0;
    std::size_t size_ = 0;
};

// Class template argument deduction (CTAD) guide:
//   RingBuffer rb{1, 2, 3};  ->  RingBuffer<int, 3>, holding 1 2 3
template <typename T, typename... U>
RingBuffer(T, U...) -> RingBuffer<T, 1 + sizeof...(U)>;

} // namespace tmpl
