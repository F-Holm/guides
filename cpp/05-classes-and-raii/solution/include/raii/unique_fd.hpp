// UniqueFd: owns a POSIX file descriptor and closes it exactly once.
// Move-only, like std::unique_ptr: copying would mean two owners closing one fd.
#pragma once

#include <filesystem>
#include <utility>

#include <fcntl.h>
#include <sys/types.h>

namespace raii {

class UniqueFd {
public:
    UniqueFd() noexcept = default;
    explicit UniqueFd(int fd) noexcept : fd_(fd) {}
    ~UniqueFd() { reset(); }

    UniqueFd(const UniqueFd &) = delete;
    UniqueFd &operator=(const UniqueFd &) = delete;

    // Moving transfers ownership and leaves the source empty (-1).
    UniqueFd(UniqueFd &&other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    UniqueFd &operator=(UniqueFd &&other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.fd_, -1));
        }
        return *this;
    }

    int get() const noexcept { return fd_; }
    explicit operator bool() const noexcept { return fd_ >= 0; }

    // Gives up ownership without closing (the caller must close it).
    [[nodiscard]] int release() noexcept { return std::exchange(fd_, -1); }

    // Closes the current descriptor (if any) and takes `fd`.
    void reset(int fd = -1) noexcept;

    // open(2) that throws std::system_error (with errno and the path) on failure.
    static UniqueFd open(const std::filesystem::path &path, int flags, mode_t mode = 0644);

private:
    int fd_ = -1;
};

} // namespace raii
