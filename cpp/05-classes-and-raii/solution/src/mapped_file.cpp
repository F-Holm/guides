#include "raii/mapped_file.hpp"

#include <cerrno>
#include <system_error>
#include <utility>

#include <sys/mman.h>
#include <sys/stat.h>

#include "raii/unique_fd.hpp"

namespace raii {

MappedFile::MappedFile(const std::filesystem::path &path) {
    UniqueFd fd = UniqueFd::open(path, O_RDONLY);  // closed automatically, even if we throw below
    struct stat st{};
    if (::fstat(fd.get(), &st) != 0) {
        throw std::system_error(errno, std::generic_category(), path.string());
    }
    if (!S_ISREG(st.st_mode)) {
        throw std::system_error(std::make_error_code(std::errc::invalid_argument), path.string() + ": not a regular file");
    }
    size_ = static_cast<std::size_t>(st.st_size);
    if (size_ > 0) {
        void *p = ::mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, fd.get(), 0);
        if (p == MAP_FAILED) {
            throw std::system_error(errno, std::generic_category(), path.string());
        }
        data_ = p;
    }
    // The mapping stays valid after the descriptor is closed (when fd goes out of scope).
}

MappedFile::~MappedFile() {
    if (data_ != nullptr) {
        ::munmap(data_, size_);
    }
}

MappedFile::MappedFile(MappedFile &&other) noexcept
    : data_(std::exchange(other.data_, nullptr)), size_(std::exchange(other.size_, 0)) {}

MappedFile &MappedFile::operator=(MappedFile &&other) noexcept {
    if (this != &other) {
        if (data_ != nullptr) {
            ::munmap(data_, size_);
        }
        data_ = std::exchange(other.data_, nullptr);
        size_ = std::exchange(other.size_, 0);
    }
    return *this;
}

} // namespace raii
