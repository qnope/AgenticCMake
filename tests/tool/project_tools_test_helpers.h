#pragma once

#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cmake/cmake_cache.h"
#include "model/project.h"
#include "presets/preset_edits.h"
#include "presets/presets_file.h"
#include "tool/preset_commands.h"
#include "tool/project_tools.h"

// The helpers shared by the tests of ProjectTools.
namespace agentic_cmake::tool::project_tools_test {

using namespace agentic_cmake::model;

inline const std::string PresetsJson = R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "debug"
    }
  ]
}
)";

// The project `app`: one executable defined at line 1 of the top-level CMakeLists.txt, with the source main.cpp.
inline Project sample_project() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .directory = 0,
               .definition_file = "CMakeLists.txt",
               .definition_line = 4,
               .editable = true};
    app.declared.sources = {{.value = "main.cpp",
                             .visibility = Visibility::Private,
                             .call = {.file = "CMakeLists.txt", .line = 5}}};
    return Project{{Directory{.source_path = ".", .targets = {"app"}}}, {app}};
}

// The text of the CMakeLists.txt of sample_project().
inline const std::string SampleCMakeLists = "cmake_minimum_required(VERSION 4.5)\n"
                                            "project(demo LANGUAGES CXX)\n"
                                            "\n"
                                            "add_executable(app)\n"
                                            "target_sources(app PRIVATE main.cpp)\n";

inline std::vector<cmake::CacheEntry> sample_entries() {
    return {cmake::CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"}};
}

inline std::vector<std::string> target_names(const PendingProject& pending) {
    std::vector<std::string> names;
    for (const auto& target : pending.project.targets()) {
        names.push_back(target.name);
    }
    return names;
}

// The presets files in memory, by path; a path that is not there has no file.
struct MemoryPresets {
    std::map<std::filesystem::path, PresetsText> texts;

    PresetsStorageFactory factory() {
        return [this](const std::filesystem::path& file) {
            return PresetsStorage{.read = [this, file]() -> std::expected<PresetsText, std::string> {
                                      const auto found = texts.find(file);
                                      return found == texts.end() ? PresetsText{} : found->second;
                                  },
                                  .write = [this, file](const PresetsText& text) -> std::expected<void, std::string> {
                                      texts[file] = text;
                                      return {};
                                  }};
        };
    }
};

// The calls of the callbacks of ProjectTools.
struct Calls {
    std::vector<std::vector<cmake::CacheEntry>> reconfigures;
    int presets_changes = 0;
    std::vector<std::string> errors;

    ProjectToolsCallbacks callbacks() {
        return {.reconfigure = [this](const std::vector<cmake::CacheEntry>& changes) -> std::expected<void, std::string> {
                    reconfigures.push_back(changes);
                    return {};
                },
                .presets_changed = [this] { ++presets_changes; },
                .error = [this](const std::string& error) { errors.push_back(error); }};
    }
};

// Runs each modifying tool once, on the target `app`, the variable CMAKE_BUILD_TYPE and the preset `debug`, and
// gives its name and its result.
inline std::vector<std::pair<std::string, std::expected<void, std::string>>> run_every_modifying_tool(
    ProjectTools& tools) {
    const presets::FieldChange field{
        .kind = presets::PresetKind::Configure, .preset = "debug", .path = {"binaryDir"}, .value = "build"};
    return {
        {"create_target", tools.create_target({.name = "util", .type = TargetType::StaticLibrary})},
        {"delete_target", tools.delete_target("app")},
        {"rename_target", tools.rename_target("app", "main")},
        {"change_target_type", tools.change_target_type("app", TargetType::StaticLibrary)},
        {"add_value", tools.add_value("app", SettingCategory::CompileDefinitions, "ONE", Visibility::Private)},
        {"remove_value", tools.remove_value("app", SettingCategory::Sources, 0)},
        {"remove_values", tools.remove_values("app", {{SettingCategory::Sources, 0}})},
        {"change_value", tools.change_value("app", SettingCategory::Sources, 0, "other.cpp")},
        {"change_visibility", tools.change_visibility("app", SettingCategory::Sources, 0, Visibility::Public)},
        {"add_source", tools.add_source("app", "other.cpp")},
        {"add_alias", tools.add_value("app", SettingCategory::Aliases, "demo::app", Visibility::None)},
        {"rename_alias", tools.change_value("app", SettingCategory::Aliases, 0, "demo::main")},
        {"remove_alias", tools.remove_value("app", SettingCategory::Aliases, 0)},
        {"add_namespace", tools.add_namespace("demo")},
        {"link_package", tools.link_package("app", {.port = "fmt", .find_package_name = "fmt",
                                                    .imported_target = "fmt::fmt"}, Visibility::Private)},
        {"apply", tools.apply()},
        {"cancel", tools.cancel()},
        {"undo", tools.undo()},
        {"redo", tools.redo()},
        {"set_variable", tools.set_variable("CMAKE_BUILD_TYPE", "Release")},
        {"configure_variables", tools.configure_variables()},
        {"discard_variables", tools.discard_variables()},
        {"cancel_variables", tools.cancel_variables()},
        {"add_preset", tools.add_preset(presets::PresetKind::Configure, "ci")},
        {"rename_preset", tools.rename_preset(presets::PresetKind::Configure, "debug", "dev")},
        {"remove_preset", tools.remove_preset(presets::PresetKind::Configure, "debug")},
        {"set_preset_field", tools.set_preset_field(field)},
        {"set_condition", tools.set_condition("app", SettingCategory::Sources, 0, {})},
        {"set_directory_condition", tools.set_directory_condition(".", std::nullopt)},
        {"create_option", tools.create_option({.name = "OPT", .help = ""})},
        {"edit_option", tools.edit_option("OPT", {.name = "OPT", .help = "Help"})},
        {"delete_option", tools.delete_option("OPT")},
    };
}

}  // namespace agentic_cmake::tool::project_tools_test
