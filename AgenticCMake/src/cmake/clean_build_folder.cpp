#include "cmake/clean_build_folder.h"

#include <algorithm>
#include <system_error>

namespace agentic_cmake::cmake {

namespace {

std::filesystem::path normal_path(const std::filesystem::path& path) {
    std::error_code error;
    auto normal = std::filesystem::weakly_canonical(std::filesystem::absolute(path), error);
    if (error) {
        normal = std::filesystem::absolute(path).lexically_normal();
    }
    if (!normal.has_filename() && normal.has_parent_path()) {
        normal = normal.parent_path();
    }
    return normal;
}

// True when `folder` is `path` or one of its parents.
bool contains(const std::filesystem::path& folder, const std::filesystem::path& path) {
    return std::ranges::mismatch(folder, path).in1 == folder.end();
}

std::expected<void, std::string> refuse(const std::filesystem::path& build, const std::string& reason) {
    return std::unexpected("Refusing to clean the folder " + build.string() + ": " + reason);
}

}  // namespace

std::expected<void, std::string> clean_build_folder(const std::filesystem::path& build,
                                                    const std::filesystem::path& source) {
    std::error_code error;
    if (!std::filesystem::exists(build, error)) {
        return {};
    }
    if (contains(normal_path(build), normal_path(source))) {
        return refuse(build, "it holds the source folder " + source.string());
    }
    if (!std::filesystem::is_regular_file(build / "CMakeCache.txt", error) &&
        !std::filesystem::is_empty(build, error)) {
        return refuse(build, "it is not empty and has no CMakeCache.txt");
    }
    std::filesystem::remove_all(build, error);
    if (error) {
        return std::unexpected("Cannot remove the folder " + build.string() + ": " + error.message());
    }
    return {};
}

}  // namespace agentic_cmake::cmake
