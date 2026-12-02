#pragma once

#include <expected>
#include <filesystem>
#include <string>

#include "loader/fwd_decls.h"

namespace agentic_cmake::loader {

// Reads the codemodel-v2 reply of the CMake File API in a build folder.
std::expected<model::Project, std::string> read_file_api_reply(const std::filesystem::path& build_folder);

}  // namespace agentic_cmake::loader
