#include "raii/unique_fd.hpp"

#include <cerrno>
#include <system_error>

#include <unistd.h>

namespace raii {

void UniqueFd::reset(int fd) noexcept {
    if (fd_ >= 0 && fd_ != fd) {
        ::close(fd_);  // errors from close cannot be reported from a destructor; see theory.md
    }
    fd_ = fd;
}

UniqueFd UniqueFd::open(const std::filesystem::path &path, int flags, mode_t mode) {
    int fd = ::open(path.c_str(), flags | O_CLOEXEC, mode);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), path.string());
    }
    return UniqueFd(fd);
}

} // namespace raii
