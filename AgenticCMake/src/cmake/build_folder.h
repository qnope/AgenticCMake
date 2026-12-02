#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace agentic_cmake::cmake {

// Succeeds when `build` holds a CMakeCache.txt whose CMAKE_HOME_DIRECTORY is `source`;
// else the error says why and names the folder.
std::expected<void, std::string> check_build_folder(const std::filesystem::path& build,
                                                    const std::filesystem::path& source);

// `<source>/build` when it is a valid build folder of `source`, else nothing.
std::optional<std::filesystem::path> default_build_folder(const std::filesystem::path& source);

}  // namespace agentic_cmake::cmake
