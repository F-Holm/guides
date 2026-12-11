// MappedFile: a read-only memory mapping of a whole file, unmapped on destruction.
#pragma once

#include <cstddef>
#include <filesystem>
#include <string_view>

namespace raii {

class MappedFile {
public:
    explicit MappedFile(const std::filesystem::path &path);  // throws std::system_error
    ~MappedFile();

    MappedFile(const MappedFile &) = delete;
    MappedFile &operator=(const MappedFile &) = delete;
    MappedFile(MappedFile &&other) noexcept;
    MappedFile &operator=(MappedFile &&other) noexcept;

    std::string_view view() const noexcept { return {static_cast<const char *>(data_), size_}; }
    std::size_t size() const noexcept { return size_; }

private:
    void *data_ = nullptr;  // nullptr for an empty file: mmap of 0 bytes is an error
    std::size_t size_ = 0;
};

} // namespace raii
