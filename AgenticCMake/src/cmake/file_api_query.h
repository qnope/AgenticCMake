#pragma once

#include <expected>
#include <filesystem>
#include <string>

namespace agentic_cmake::cmake {

// Writes the stateful File API query of Agentic CMake, requesting codemodel version 2, in a build folder.
std::expected<void, std::string> write_file_api_query(const std::filesystem::path& build);

}  // namespace agentic_cmake::cmake
