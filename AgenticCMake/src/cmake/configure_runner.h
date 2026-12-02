#pragma once

#include <expected>
#include <string>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

// Runs a configure command: its output on success, else its output or the start error.
std::expected<std::string, std::string> run_configure(const ConfigureCommand& command);

}  // namespace agentic_cmake::cmake
