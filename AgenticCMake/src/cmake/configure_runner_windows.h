#pragma once

#include <expected>
#include <string>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

#ifdef _WIN32
// Runs the command with its output and error streams merged in one pipe.
std::expected<std::string, std::string> run_process_windows(const ConfigureCommand& command);
#endif

}  // namespace agentic_cmake::cmake
