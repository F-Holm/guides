// std::unique_ptr with custom deleters, for resources from C APIs.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <cerrno>

namespace smart {

// A stateless deleter type (a lambda in an unevaluated context, C++20): the
// unique_ptr stays the size of one pointer.
using FilePtr = std::unique_ptr<std::FILE, decltype([](std::FILE *f) { std::fclose(f); })>;
static_assert(sizeof(FilePtr) == sizeof(std::FILE *));

inline FilePtr open_file(const std::string &path, const char *mode) {
    FilePtr f(std::fopen(path.c_str(), mode));
    if (!f) {
        throw std::system_error(errno, std::generic_category(), path);
    }
    return f;
}

// Memory from malloc (e.g. returned by strdup or a C library) must go back to free.
struct FreeDeleter {
    void operator()(void *p) const noexcept { std::free(p); }
};
template <typename T>
using CPtr = std::unique_ptr<T, FreeDeleter>;

} // namespace smart
