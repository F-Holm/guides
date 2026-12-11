// TempDir: a fresh private directory, removed with its contents on destruction.
#pragma once

#include <filesystem>

namespace raii {

class TempDir {
public:
    explicit TempDir(const char *prefix = "raii");  // throws std::system_error
    ~TempDir();

    TempDir(const TempDir &) = delete;
    TempDir &operator=(const TempDir &) = delete;
    TempDir(TempDir &&other) noexcept;
    TempDir &operator=(TempDir &&other) noexcept;

    const std::filesystem::path &path() const noexcept { return path_; }

private:
    std::filesystem::path path_;  // empty once moved from
};

} // namespace raii
