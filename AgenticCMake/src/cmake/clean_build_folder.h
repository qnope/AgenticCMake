#pragma once

#include <expected>
#include <filesystem>
#include <string>

namespace agentic_cmake::cmake {

// Removes the build folder `build` of the source folder `source` and everything in it.
// Refuses, with an error that names the folder, when `build` is `source` or one of its parents,
// or when it is not empty and has no CMakeCache.txt. A folder that does not exist is left as is.
std::expected<void, std::string> clean_build_folder(const std::filesystem::path& build,
                                                    const std::filesystem::path& source);

}  // namespace agentic_cmake::cmake
