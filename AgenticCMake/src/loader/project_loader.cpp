#include "loader/project_loader.h"

#include <utility>

#include "cmake/build_folder.h"
#include "cmake/configure_command.h"
#include "cmake/file_api_query.h"
#include "loader/file_api_reply.h"

namespace agentic_cmake::loader {

namespace {

using LoadResult = std::expected<LoadedProject, std::string>;

// The build folder and the command that configures it: B12 for an existing build folder, else B13.
std::expected<std::pair<std::filesystem::path, cmake::ConfigureCommand>, std::string> plan_configure(
    const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
    const std::vector<cmake::CacheEntry>& changes) {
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
    return std::pair{*existing, cmake::configure_command_for_build(*existing, *cache, changes)};
}

LoadResult read_build_folder(const std::filesystem::path& build) {
    auto project = read_file_api_reply(build);
    if (!project) {
        return std::unexpected(project.error());
    }
    auto cache = cmake::read_cmake_cache(build / "CMakeCache.txt");
    if (!cache) {
        return std::unexpected(cache.error());
    }
    return LoadedProject{.project = std::move(*project), .cache = std::move(*cache), .build_folder = build};
}

}  // namespace

LoadResult load_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
                        const ConfigureRunner& run) {
    return load_project(source, build, {}, run);
}

LoadResult load_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
                        const std::vector<cmake::CacheEntry>& changes, const ConfigureRunner& run) {
    const auto plan = plan_configure(source, build, changes);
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

}  // namespace agentic_cmake::loader
