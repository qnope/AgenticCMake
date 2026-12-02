module;

#include <expected>
#include <utility>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

export module agentic_cmake.model.project_loader;

import agentic_cmake.model.project;
import agentic_cmake.cmake.build_folder;
import agentic_cmake.cmake.cmake_cache;
import agentic_cmake.cmake.configure_command;
import agentic_cmake.cmake.configure_runner;
import agentic_cmake.cmake.file_api_query;
import agentic_cmake.cmake.file_api_reply;

export namespace agentic_cmake::model {

// A loaded project: its model, the entries of its CMakeCache.txt and its build folder.
struct LoadedProject {
    Project project;
    std::vector<cmake::CacheEntry> cache;
    std::filesystem::path build_folder;
};

// Runs a configure command: its output, else the CMake output or the start error.
using ConfigureRunner = std::function<std::expected<std::string, std::string>(const cmake::ConfigureCommand&)>;

}  // namespace agentic_cmake::model

namespace agentic_cmake::model {

using LoadResult = std::expected<LoadedProject, std::string>;

// The build folder and the command that configures it: B12 for an existing build folder, else B13.
std::expected<std::pair<std::filesystem::path, cmake::ConfigureCommand>, std::string> plan_configure(
    const std::filesystem::path& source, const std::optional<std::filesystem::path>& build) {
    const auto existing = build ? build : cmake::default_build_folder(source);
    if (!existing) {
        return std::pair{source / "build", cmake::configure_command_for_source(source)};
    }
    if (const auto valid = cmake::check_build_folder(*existing, source); !valid) {
        return std::unexpected(valid.error());
    }
    const auto cache = cmake::read_cmake_cache(*existing / "CMakeCache.txt");
    if (!cache) {
        return std::unexpected(cache.error());
    }
    return std::pair{*existing, cmake::configure_command_for_build(*existing, *cache)};
}

LoadResult read_build_folder(const std::filesystem::path& build) {
    auto project = cmake::read_file_api_reply(build);
    if (!project) {
        return std::unexpected(project.error());
    }
    auto cache = cmake::read_cmake_cache(build / "CMakeCache.txt");
    if (!cache) {
        return std::unexpected(cache.error());
    }
    return LoadedProject{.project = std::move(*project), .cache = std::move(*cache), .build_folder = build};
}

}  // namespace agentic_cmake::model

export namespace agentic_cmake::model {

// Configures `source` into `build`, or into its default build folder, then reads the project and its cache.
LoadResult load_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
                        const ConfigureRunner& run = cmake::run_configure) {
    const auto plan = plan_configure(source, build);
    if (!plan) {
        return std::unexpected(plan.error());
    }
    const auto& [folder, command] = *plan;
    if (const auto query = cmake::write_file_api_query(folder); !query) {
        return std::unexpected(query.error());
    }
    if (const auto output = run(command); !output) {
        return std::unexpected(output.error());
    }
    return read_build_folder(folder);
}

}  // namespace agentic_cmake::model
