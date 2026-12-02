module;

#include <algorithm>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>

export module agentic_cmake.cmake.build_folder;

import agentic_cmake.cmake.cmake_cache;

namespace agentic_cmake::cmake {

// Canonical form when the path exists, else the lexically normal form without a trailing slash.
std::filesystem::path canonical_path(const std::filesystem::path& path) {
    std::error_code error;
    auto canonical = std::filesystem::weakly_canonical(path, error);
    if (error) {
        canonical = path.lexically_normal();
    }
    if (!canonical.has_filename() && canonical.has_parent_path()) {
        canonical = canonical.parent_path();
    }
    return canonical;
}

} // namespace agentic_cmake::cmake

export namespace agentic_cmake::cmake {

// Succeeds when `build` holds a CMakeCache.txt whose CMAKE_HOME_DIRECTORY is `source`;
// else the error says why and names the folder.
std::expected<void, std::string> check_build_folder(const std::filesystem::path& build,
                                                    const std::filesystem::path& source) {
    const auto cache_path = build / "CMakeCache.txt";
    std::error_code error;
    if (!std::filesystem::is_regular_file(cache_path, error)) {
        return std::unexpected("The folder " + build.string() + " has no CMakeCache.txt");
    }
    const auto entries = read_cmake_cache(cache_path);
    if (!entries) {
        return std::unexpected(entries.error());
    }
    const auto home = std::ranges::find(*entries, std::string("CMAKE_HOME_DIRECTORY"), &CacheEntry::name);
    if (home == entries->end()) {
        return std::unexpected("The CMakeCache.txt of " + build.string() + " has no CMAKE_HOME_DIRECTORY");
    }
    if (canonical_path(home->value) != canonical_path(source)) {
        return std::unexpected("The folder " + build.string() + " is the build folder of another source: " +
                               home->value);
    }
    return {};
}

// `<source>/build` when it is a valid build folder of `source`, else nothing.
std::optional<std::filesystem::path> default_build_folder(const std::filesystem::path& source) {
    auto build = source / "build";
    if (check_build_folder(build, source)) {
        return build;
    }
    return std::nullopt;
}

} // namespace agentic_cmake::cmake
