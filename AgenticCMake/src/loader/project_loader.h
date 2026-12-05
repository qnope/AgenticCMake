#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cmake/cmake_cache.h"
#include "cmake/configure_runner.h"
#include "cmake/fwd_decls.h"
#include "loader/fwd_decls.h"
#include "model/project.h"
#include "presets/preset_macros.h"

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

// What the macros of a preset read from the host: its CMake system name ("Linux", "Windows", "Darwin") and
// its process environment.
struct PresetHost {
    std::string system_name;
    presets::EnvironmentLookup environment;
};

// The host this program runs on, with its real process environment.
PresetHost current_preset_host();

// Configures `source` with the configure preset `preset` of `configure_presets` (`cmake --preset <name>`, run
// in `source`, with the CMAKE_COMMAND of the cache of its binaryDir when there is one), then reads the
// project and its cache from the binaryDir of the preset, resolved with its inherited values and macros.
// A preset without binaryDir gives "no binaryDir" and runs nothing.
std::expected<LoadedProject, std::string> load_project(const std::filesystem::path& source,
                                                       const std::vector<SourcedPreset>& configure_presets,
                                                       std::string_view preset,
                                                       const ConfigureRunner& run = cmake::run_configure,
                                                       const PresetHost& host = current_preset_host());

}  // namespace agentic_cmake::loader
