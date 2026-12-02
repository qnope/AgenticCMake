#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

// A program and its arguments, run without a shell.
struct ConfigureCommand {
    std::string program;
    std::vector<std::string> arguments;
};

// Reconfigures an existing build folder with the cmake that created its cache.
ConfigureCommand configure_command_for_build(const std::filesystem::path& build,
                                             const std::vector<CacheEntry>& cache);

// Configures a source folder into <source>/build with the cmake of the PATH.
ConfigureCommand configure_command_for_source(const std::filesystem::path& source);

}  // namespace agentic_cmake::cmake
