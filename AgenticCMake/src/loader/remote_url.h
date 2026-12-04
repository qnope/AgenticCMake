#pragma once

#include <expected>
#include <string>
#include <string_view>

namespace agentic_cmake::loader {

// The URL of the root CMakeLists.txt to download for the URL the user typed.
std::string root_cmakelists_url(std::string_view url);

// The URL of the file at `relative_path` (relative to the project root) next to the root CMakeLists.txt
// at `root_url`, or an error when the path leaves the project root.
std::expected<std::string, std::string> file_url(std::string_view root_url, std::string_view relative_path);

}  // namespace agentic_cmake::loader
