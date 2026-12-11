// Vec<T>: a minimal std::vector, to see what move semantics are for.
//   - storage is raw memory; elements are created with placement new (std::construct_at)
//     and destroyed explicitly (std::destroy_at);
//   - when it grows, elements are MOVED to the new storage if their move constructor
//     is noexcept, and COPIED otherwise (std::move_if_noexcept), so that a failure
//     halfway leaves the vector unchanged (the strong exception guarantee).
#pragma once

#include <algorithm>
#include <cstddef>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

namespace movelab {

template <typename T>
class Vec {
public:
    Vec() noexcept = default;
    ~Vec() { destroy_and_free(data_, size_); }

    // Delegating to Vec() matters: once a delegated-to constructor has finished,
    // the object exists, so if a copy below throws, ~Vec() runs and destroys the
    // elements already copied. Without the delegation they would leak.
    Vec(const Vec &other) : Vec() {
        reserve(other.size_);
        for (const T &x : other) {
            push_back(x);
        }
    }
    Vec(Vec &&other) noexcept
        : data_(std::exchange(other.data_, nullptr)),
          size_(std::exchange(other.size_, 0)),
          capacity_(std::exchange(other.capacity_, 0)) {}
    Vec &operator=(Vec other) noexcept {  // copy-and-swap (exercise 05)
        swap(other);
        return *this;
    }
    void swap(Vec &other) noexcept {
        std::swap(data_, other.data_);
        std::swap(size_, other.size_);
        std::swap(capacity_, other.capacity_);
    }

    // Two overloads: lvalues are copied in, rvalues (temporaries, std::move(x)) moved in.
    void push_back(const T &value) { emplace_back(value); }
    void push_back(T &&value) { emplace_back(std::move(value)); }

    // Perfect forwarding: the arguments reach T's constructor with their original
    // value category, so the element is built in place, with no temporary.
    template <typename... Args>
    T &emplace_back(Args &&...args) {
        if (size_ == capacity_) {
            // The new element is built in the NEW storage before the old elements
            // move: `args` may refer to an element of this very vector (v.push_back(v[0])).
            std::size_t cap = capacity_ ? capacity_ * 2 : 1;
            T *fresh = allocate(cap);
            try {
                std::construct_at(fresh + size_, std::forward<Args>(args)...);
            } catch (...) {
                deallocate(fresh, cap);
                throw;
            }
            try {
                relocate(data_, size_, fresh);
            } catch (...) {
                std::destroy_at(fresh + size_);
                deallocate(fresh, cap);
                throw;
            }
            destroy_and_free(data_, size_);
            data_ = fresh;
            capacity_ = cap;
        } else {
            std::construct_at(data_ + size_, std::forward<Args>(args)...);
        }
        return data_[size_++];
    }

    void reserve(std::size_t n) {
        if (n <= capacity_) {
            return;
        }
        T *fresh = allocate(n);
        try {
            relocate(data_, size_, fresh);
        } catch (...) {
            deallocate(fresh, n);
            throw;
        }
        destroy_and_free(data_, size_);
        data_ = fresh;
        capacity_ = n;
    }

    void pop_back() noexcept { std::destroy_at(data_ + --size_); }

    T &operator[](std::size_t i) noexcept { return data_[i]; }
    const T &operator[](std::size_t i) const noexcept { return data_[i]; }
    T &at(std::size_t i) {
        if (i >= size_) {
            throw std::out_of_range("Vec::at");
        }
        return data_[i];
    }
    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }
    T *begin() noexcept { return data_; }
    T *end() noexcept { return data_ + size_; }
    const T *begin() const noexcept { return data_; }
    const T *end() const noexcept { return data_ + size_; }

private:
    static T *allocate(std::size_t n) { return static_cast<T *>(::operator new(n * sizeof(T), std::align_val_t{alignof(T)})); }
    static void deallocate(T *p, std::size_t) noexcept { ::operator delete(p, std::align_val_t{alignof(T)}); }

    // Moves (if noexcept) or copies [from, from+n) into uninitialized `to`.
    // If a copy throws, the elements already built in `to` are destroyed, and
    // the source is untouched.
    static void relocate(T *from, std::size_t n, T *to) {
        std::size_t built = 0;
        try {
            for (; built < n; ++built) {
                std::construct_at(to + built, std::move_if_noexcept(from[built]));
            }
        } catch (...) {
            std::destroy_n(to, built);
            throw;
        }
    }

    void destroy_and_free(T *p, std::size_t n) noexcept {
        if (p != nullptr) {
            std::destroy_n(p, n);
            deallocate(p, capacity_);
        }
    }

    T *data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
};

} // namespace movelab
