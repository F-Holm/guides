// Buffer: a growable byte buffer that owns a raw new[] array.
// It shows the rule of five: since it manages a resource by hand, it must define
// the destructor, both copies and both moves. (Real code would hold a
// std::vector<char> and need none of them: the rule of zero.)
#pragma once

#include <cstddef>
#include <string_view>

namespace raii {

class Buffer {
public:
    Buffer() noexcept = default;
    explicit Buffer(std::string_view text);
    ~Buffer();

    Buffer(const Buffer &other);                 // deep copy
    Buffer(Buffer &&other) noexcept;             // steal
    Buffer &operator=(Buffer other) noexcept;    // copy-and-swap: covers copy AND move assignment

    friend void swap(Buffer &a, Buffer &b) noexcept;

    void append(std::string_view text);
    std::string_view view() const noexcept { return {data_, size_}; }
    std::size_t size() const noexcept { return size_; }
    std::size_t capacity() const noexcept { return capacity_; }

    // Instrumentation for the tests: arrays currently allocated by all Buffers.
    static long live_allocations() noexcept { return live_; }

private:
    void reserve(std::size_t n);

    char *data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;
    static inline long live_ = 0;
};

} // namespace raii
