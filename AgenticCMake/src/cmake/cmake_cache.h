#pragma once

#include <expected>
#include <filesystem>
#include <string>
#include <vector>

namespace agentic_cmake::cmake {

// A variable of a CMakeCache.txt.
// The {} initializers let designated initializers omit fields without -Wmissing-field-initializers.
struct CacheEntry {
    std::string name{};
    std::string type{};
    std::string value{};
    std::string help{};
    bool advanced = false;
};

// Reads the entries of a CMakeCache.txt, without the INTERNAL ones except
// CMAKE_COMMAND and CMAKE_HOME_DIRECTORY; the error names the path.
std::expected<std::vector<CacheEntry>, std::string> read_cmake_cache(const std::filesystem::path& path);

}  // namespace agentic_cmake::cmake
