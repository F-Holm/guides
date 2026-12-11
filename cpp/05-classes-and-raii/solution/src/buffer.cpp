#include "raii/buffer.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace raii {

Buffer::Buffer(std::string_view text) { append(text); }

Buffer::~Buffer() {
    if (data_ != nullptr) {
        delete[] data_;
        --live_;
    }
}

Buffer::Buffer(const Buffer &other) {
    if (other.size_ > 0) {
        reserve(other.size_);
        std::memcpy(data_, other.data_, other.size_);
        size_ = other.size_;
    }
}

Buffer::Buffer(Buffer &&other) noexcept
    : data_(std::exchange(other.data_, nullptr)),
      size_(std::exchange(other.size_, 0)),
      capacity_(std::exchange(other.capacity_, 0)) {}

// `other` is a copy (for an lvalue argument) or a moved-into value (for an
// rvalue): swapping with it, then letting it die, implements both assignments,
// handles self-assignment, and gives the strong exception guarantee (the only
// thing that can throw, the copy, happens before *this is touched).
Buffer &Buffer::operator=(Buffer other) noexcept {
    swap(*this, other);
    return *this;
}

void swap(Buffer &a, Buffer &b) noexcept {
    using std::swap;
    swap(a.data_, b.data_);
    swap(a.size_, b.size_);
    swap(a.capacity_, b.capacity_);
}

void Buffer::append(std::string_view text) {
    if (size_ + text.size() > capacity_) {
        reserve(std::max(size_ + text.size(), capacity_ * 2));
    }
    if (!text.empty()) {
        std::memcpy(data_ + size_, text.data(), text.size());
        size_ += text.size();
    }
}

void Buffer::reserve(std::size_t n) {
    char *p = new char[n];  // may throw std::bad_alloc: nothing has changed yet
    ++live_;
    if (size_ > 0) {
        std::memcpy(p, data_, size_);
    }
    if (data_ != nullptr) {
        delete[] data_;
        --live_;
    }
    data_ = p;
    capacity_ = n;
}

} // namespace raii
