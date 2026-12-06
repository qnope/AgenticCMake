#include "loader/project_loader.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <utility>

#include <QtGlobal>

#include "cmake/build_folder.h"
#include "cmake/configure_command.h"
#include "cmake/file_api_query.h"
#include "loader/file_api_reply.h"
#include "loader/presets_loader.h"
#include "presets/preset_run_command.h"
#include "presets/presets_file.h"

namespace agentic_cmake::loader {

namespace {

using LoadResult = LoadOutcome;

// A failure that is not the one of the configure.
std::unexpected<LoadFailure> failure(std::string message) {
    return std::unexpected{LoadFailure{.message = std::move(message)}};
}

// The configure into `folder` failed with `output`.
std::unexpected<LoadFailure> failed_configure(const std::filesystem::path& folder, std::string output) {
    return std::unexpected{LoadFailure{.message = output,
                                       .configure = FailedConfigure{.build_folder = folder, .output = output}}};
}

// The build folder and the command that configures it: B12 for an existing build folder, else B13.
std::expected<std::pair<std::filesystem::path, cmake::ConfigureCommand>, std::string> plan_configure(
    const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
    const std::vector<cmake::CacheEntry>& changes) {
    if (build && !std::filesystem::exists(*build)) {
        return std::pair{*build, cmake::configure_command_for_new_build(source, *build, changes)};
    }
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

// The bytes of a file, or nothing when it cannot be read.
std::optional<std::string> saved_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

// Writes the saved bytes back: cmake stores the -D values in the cache even when the configure fails.
void restore_file(const std::filesystem::path& path, const std::optional<std::string>& saved) {
    if (saved) {
        std::ofstream(path, std::ios::binary | std::ios::trunc) << *saved;
    }
}

// The project and the cache of `build`, configured with `output`.
LoadResult read_build_folder(const std::filesystem::path& build, std::string output) {
    auto project = read_file_api_reply(build);
    if (!project) {
        return failure(project.error());
    }
    auto cache = cmake::read_cmake_cache(build / "CMakeCache.txt");
    if (!cache) {
        return failure(cache.error());
    }
    return LoadedProject{.project = std::move(*project),
                         .cache = std::move(*cache),
                         .build_folder = build,
                         .output = std::move(output)};
}

// Configures the build folder with `command` after writing the File API query in it, then reads it.
LoadResult configure_and_read(const std::filesystem::path& folder, const cmake::ConfigureCommand& command,
                              const ConfigureRunner& run) {
    if (const auto query = cmake::write_file_api_query(folder); !query) {
        return failure(query.error());
    }
    auto output = run(command);
    if (!output) {
        return failed_configure(folder, std::move(output.error()));
    }
    return read_build_folder(folder, std::move(*output));
}

// The binaryDir of the configure preset `name`, with its macros expanded for `source` and `host`.
std::expected<std::string, std::string> preset_binary_dir(const std::filesystem::path& source,
                                                          const std::vector<SourcedPreset>& configure_presets,
                                                          std::string_view name, const PresetHost& host) {
    std::vector<presets::Preset> plain_presets;
    plain_presets.reserve(configure_presets.size());
    std::ranges::transform(configure_presets, std::back_inserter(plain_presets), &SourcedPreset::preset);
    const auto named = std::ranges::find(configure_presets, name,
                                         [](const SourcedPreset& sourced) { return sourced.preset.name; });
    const auto file_dir = named == configure_presets.end() ? source : (source / named->file).parent_path();
    return presets::resolve_binary_dir(plain_presets, name,
                                       {.source_dir = source.generic_string(),
                                        .file_dir = file_dir.generic_string(),
                                        .host_system_name = host.system_name,
                                        .process_environment = host.environment});
}

// The CMAKE_COMMAND of the cache of `build`, if it has one.
std::optional<std::filesystem::path> cached_cmake_command(const std::filesystem::path& build) {
    const auto cache = cmake::read_cmake_cache(build / "CMakeCache.txt");
    if (!cache) {
        return std::nullopt;
    }
    const auto found = std::ranges::find(*cache, std::string("CMAKE_COMMAND"), &cmake::CacheEntry::name);
    return found == cache->end() ? std::nullopt : std::optional<std::filesystem::path>(found->value);
}

std::string host_system_name() {
#if defined(_WIN32)
    return "Windows";
#elif defined(__APPLE__)
    return "Darwin";
#elif defined(__FreeBSD__)
    return "FreeBSD";
#else
    return "Linux";
#endif
}

std::optional<std::string> process_variable(std::string_view name) {
    // Qt's reading of the environment: portable, and without the getenv deprecation of MSVC.
    const auto key = std::string(name);
    if (!qEnvironmentVariableIsSet(key.c_str())) {
        return std::nullopt;
    }
    return qEnvironmentVariable(key.c_str()).toStdString();
}

}  // namespace

PresetHost current_preset_host() {
    return {.system_name = host_system_name(), .environment = process_variable};
}

LoadResult load_project(const std::filesystem::path& source, const std::vector<SourcedPreset>& configure_presets,
                        std::string_view preset, const ConfigureRunner& run, const PresetHost& host) {
    const auto binary_dir = preset_binary_dir(source, configure_presets, preset, host);
    if (!binary_dir) {
        return failure(binary_dir.error());
    }
    const std::filesystem::path build(*binary_dir);
    const auto command =
        presets::preset_run_command(presets::PresetKind::Configure, preset, source, cached_cmake_command(build));
    return configure_and_read(
        build, {.program = command.program, .arguments = command.arguments, .working_folder = command.working_folder},
        run);
}

LoadResult load_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
                        const ConfigureRunner& run) {
    return load_project(source, build, {}, run);
}

LoadResult load_project(const std::filesystem::path& source, const std::optional<std::filesystem::path>& build,
                        const std::vector<cmake::CacheEntry>& changes, const ConfigureRunner& run) {
    const auto plan = plan_configure(source, build, changes);
    if (!plan) {
        return failure(plan.error());
    }
    const auto& [folder, command] = *plan;
    const auto cache = folder / "CMakeCache.txt";
    const auto saved_cache = saved_file(cache);
    auto loaded = configure_and_read(folder, command, run);
    if (!loaded && loaded.error().configure) {
        restore_file(cache, saved_cache);
    }
    return loaded;
}

}  // namespace agentic_cmake::loader
