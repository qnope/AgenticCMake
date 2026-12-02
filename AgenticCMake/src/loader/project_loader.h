#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "cmake/configure_runner.h"
#include "cmake/fwd_decls.h"
#include "model/project.h"

namespace agentic_cmake::loader {

// A loaded project: its model, the entries of its CMakeCache.txt and its build folder.
struct LoadedProject {
    model::Project project;
    std::vector<cmake::CacheEntry> cache;
    std::filesystem::path build_folder;
};

// Runs a configure command: its output, else the CMake output or the start error.
using ConfigureRunner = std::function<std::expected<std::string, std::string>(const cmake::ConfigureCommand&)>;

// Configures `source` into `build`, or into its default build folder, then reads the project and its cache.
std::expected<LoadedProject, std::string> load_project(const std::filesystem::path& source,
                                                       const std::optional<std::filesystem::path>& build,
                                                       const ConfigureRunner& run = cmake::run_configure);

// The same, configuring with one -D NAME:TYPE=VALUE argument per change.
std::expected<LoadedProject, std::string> load_project(const std::filesystem::path& source,
                                                       const std::optional<std::filesystem::path>& build,
                                                       const std::vector<cmake::CacheEntry>& changes,
                                                       const ConfigureRunner& run = cmake::run_configure);

}  // namespace agentic_cmake::loader
