#include "read_tool_calls_fixture.h"

#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "model/pending_project.h"
#include "tool/empty_folder.h"

namespace agentic_cmake::read_tools_fixture {

using model::Directory;
using model::Target;
using model::TargetType;
using model::Visibility;

namespace {

model::SettingValue value_of(std::string value, Visibility visibility, const std::string& file) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = file, .line = 2}};
}

Target target(std::string name, TargetType type, std::size_t directory, const std::string& folder,
              std::string source) {
    const auto file = folder + "/CMakeLists.txt";
    Target result{.name = std::move(name),
                  .type = type,
                  .directory = directory,
                  .definition_file = file,
                  .definition_line = 1,
                  .editable = true};
    result.declared.sources = {value_of(std::move(source), Visibility::Private, file)};
    return result;
}

// `core` defines CORE, and WIN_ONLY in Debug in the `if(WIN32)` branch of its chain `if(WIN32) else()`.
Target core_target() {
    auto core = target("core", TargetType::StaticLibrary, 2, "libs/core", "core.cpp");
    core.chains = {{OnWindows, std::nullopt}};
    auto win_only = value_of("WIN_ONLY", Visibility::Private, "libs/core/CMakeLists.txt");
    win_only.branch = model::ChainBranch{.chain = 0, .branch = 0};
    win_only.configuration = InDebug;
    core.declared.compile_definitions = {value_of("CORE", Visibility::Public, "libs/core/CMakeLists.txt"),
                                         win_only};
    return core;
}

}  // namespace

model::Project demo_project() {
    std::vector<Directory> directories{
        Directory{.source_path = ".", .subdirectories = {1, 3}, .condition_editable = true},
        Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}, .condition_editable = true},
        Directory{.source_path = "libs/core", .parent = 1, .targets = {"core"}, .condition_editable = true},
        Directory{.source_path = "app", .parent = 0, .targets = {"app"}, .condition = UseApp},
    };
    std::vector<model::DeclaredOption> options{
        {.name = "USE_APP", .help = "Build the app", .default_on = true, .file = "CMakeLists.txt", .line = 1,
         .editable = true}};
    return model::Project{std::move(directories),
                          {core_target(), target("app", TargetType::Executable, 3, "app", "main.cpp")},
                          {},
                          "demo",
                          {},
                          std::move(options)};
}

// The folders on disk of demo_project().
tool::FolderReaderFactory demo_folders() {
    std::map<std::string, tool::FolderContent> disk{
        {".", {.entries = {"CMakeLists.txt", "libs", "app"},
               .cmake_lists = "option(USE_APP \"Build the app\" ON)\nadd_subdirectory(libs)\n"
                              "if(USE_APP)\n  add_subdirectory(app)\nendif()\n"}},
        {"libs", {.entries = {"CMakeLists.txt", "core"}, .cmake_lists = "add_subdirectory(core)\n"}},
        {"libs/core", {.entries = {"CMakeLists.txt", "core.cpp"},
                       .cmake_lists = "add_library(core STATIC)\ntarget_sources(core PRIVATE core.cpp)\n"}},
        {"app", {.entries = {"CMakeLists.txt", "main.cpp"},
                 .cmake_lists = "add_executable(app)\ntarget_sources(app PRIVATE main.cpp)\n"}},
    };
    return [disk = std::move(disk)](const std::filesystem::path&) -> tool::FolderReader {
        return [disk](const std::string& folder) {
            const auto found = disk.find(folder);
            return found == disk.end() ? tool::FolderContent{} : found->second;
        };
    };
}

const std::string ProjectPresets = R"({
  "version": 6,
  "configurePresets": [{"name": "debug", "binaryDir": "${sourceDir}/build/debug"}],
  "buildPresets": [{"name": "debug", "configurePreset": "debug"}]
})";

const std::string UserPresets = R"({
  "version": 6,
  "configurePresets": [{"name": "mine", "inherits": "debug", "cacheVariables": {"B": "1", "A": "2"}}]
})";

// CMakePresets.json and CMakeUserPresets.json in memory.
tool::PresetsStorage memory_presets(const std::filesystem::path& file) {
    const auto text = file.filename() == "CMakeUserPresets.json" ? UserPresets : ProjectPresets;
    return {.read = [text]() -> std::expected<tool::PresetsText, std::string> { return text; },
            .write = [](const tool::PresetsText&) -> std::expected<void, std::string> { return {}; }};
}

std::vector<cmake::CacheEntry> cache_entries() {
    return {cmake::CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"},
            cmake::CacheEntry{.name = "OPT", .type = "BOOL", .value = "OFF"}};
}

}  // namespace agentic_cmake::read_tools_fixture
