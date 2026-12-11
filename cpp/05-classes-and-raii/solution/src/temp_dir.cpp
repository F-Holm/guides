#include "raii/temp_dir.hpp"

#include <cerrno>
#include <cstdlib>
#include <string>
#include <system_error>
#include <utility>

namespace raii {

TempDir::TempDir(const char *prefix) {
    std::string pattern = (std::filesystem::temp_directory_path() / prefix).string() + "-XXXXXX";
    if (::mkdtemp(pattern.data()) == nullptr) {  // creates it with mode 0700
        throw std::system_error(errno, std::generic_category(), "mkdtemp");
    }
    path_ = pattern;
}

TempDir::~TempDir() {
    if (!path_.empty()) {
        std::error_code ec;  // the non-throwing overload: destructors must not throw
        std::filesystem::remove_all(path_, ec);
    }
}

TempDir::TempDir(TempDir &&other) noexcept : path_(std::exchange(other.path_, {})) {}

TempDir &TempDir::operator=(TempDir &&other) noexcept {
    if (this != &other) {
        TempDir old(std::move(*this));  // the old directory is removed when `old` dies
        path_ = std::exchange(other.path_, {});
    }
    return *this;
}

} // namespace raii
