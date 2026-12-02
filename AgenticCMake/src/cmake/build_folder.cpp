#include "cmake/build_folder.h"

#include <algorithm>
#include <system_error>

#include "cmake/cmake_cache.h"

namespace agentic_cmake::cmake {

namespace {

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

}  // namespace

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

std::optional<std::filesystem::path> default_build_folder(const std::filesystem::path& source) {
    auto build = source / "build";
    if (check_build_folder(build, source)) {
        return build;
    }
    return std::nullopt;
}

}  // namespace agentic_cmake::cmake
