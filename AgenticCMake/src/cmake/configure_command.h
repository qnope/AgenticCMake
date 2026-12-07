#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "cmake/fwd_decls.h"

namespace agentic_cmake::cmake {

// A program and its arguments, run without a shell, in `working_folder` when given, else in the current folder.
struct ConfigureCommand {
    std::string program;
    std::vector<std::string> arguments;
    std::optional<std::filesystem::path> working_folder = std::nullopt;
};

// Reconfigures an existing build folder with the cmake that created its cache.
ConfigureCommand configure_command_for_build(const std::filesystem::path& build,
                                             const std::vector<CacheEntry>& cache);

// The same, with one -D NAME:TYPE=VALUE argument per change, before the build folder.
ConfigureCommand configure_command_for_build(const std::filesystem::path& build,
                                             const std::vector<CacheEntry>& cache,
                                             const std::vector<CacheEntry>& changes);

// Configures a source folder into the build folder `build`, which does not exist yet (cleaned), with the cmake
// of the PATH and one -D NAME:TYPE=VALUE argument per change.
ConfigureCommand configure_command_for_new_build(const std::filesystem::path& source,
                                                 const std::filesystem::path& build,
                                                 const std::vector<CacheEntry>& changes);

// Configures a source folder into <source>/build with the cmake of the PATH.
ConfigureCommand configure_command_for_source(const std::filesystem::path& source);

}  // namespace agentic_cmake::cmake
