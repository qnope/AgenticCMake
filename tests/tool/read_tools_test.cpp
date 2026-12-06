#include <gtest/gtest.h>

#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "cmake/cmake_cache.h"
#include "presets/presets_file.h"
#include "tool/command.h"  // the CommandStack of the test destroys its commands
#include "tool/command_stack.h"
#include "tool/edit_commands.h"
#include "tool/preset_commands.h"
#include "tool/project_editing.h"
#include "tool/read_tools.h"
#include "tool/target_tools.h"
#include "tool/variable_editing.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::presets::Json;
using agentic_cmake::presets::PresetKind;

namespace {

const std::filesystem::path SourceFolder = "/dev/MyEngine";

SettingValue declared_value(std::string value) {
    return {.value = std::move(value), .visibility = Visibility::Public, .call = {.file = "CMakeLists.txt", .line = 2}};
}

// The project `MyEngine`: `app` links `core`; `core` declares the definition `CORE` and, as cmake computed it, also `CORE_EXTRA`.
Project sample_project() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .dependencies = {"core"},
               .definition_file = "CMakeLists.txt",
               .definition_line = 1,
               .editable = true};
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 5,
                .editable = true};
    core.declared.compile_definitions = {declared_value("CORE")};
    TargetSettings effective;
    effective.compile_definitions = {SettingValue{.value = "CORE"}, SettingValue{.value = "CORE_EXTRA"}};
    core.effective = effective;
    return Project{{Directory{.source_path = ".", .targets = {"app", "core"}}}, {app, core}, {}, "MyEngine"};
}

std::vector<CacheEntry> loaded_entries() {
    return {CacheEntry{.name = "CMAKE_BUILD_TYPE", .type = "STRING", .value = "Debug"},
            CacheEntry{.name = "OPT", .type = "BOOL", .value = "OFF"}};
}

// The editing of a project and of its variables, on one command stack, as the app holds them.
class ReadToolsTest : public ::testing::Test {
protected:
    void load(bool read_only = false) {
        editing.loaded(LoadKind::Open, sample_project(), SourceFolder, read_only);
        variables.set_entries(loaded_entries());
    }

    void rename_core_to_base() { ASSERT_TRUE(TargetTools{*editing.session()}.rename_target("core", "base").has_value()); }

    ProjectEditing editing;
    VariableEditing variables{editing.stack(), [](const std::vector<CacheEntry>&) {}};
};

std::vector<std::string> names(const Project& project) {
    std::vector<std::string> result;
    for (const auto& target : project.targets()) {
        result.push_back(target.name);
    }
    return result;
}

std::vector<std::string> values(const std::vector<SettingValue>& settings) {
    std::vector<std::string> result;
    for (const auto& setting : settings) {
        result.push_back(setting.value);
    }
    return result;
}

PresetsStorage memory_storage(PresetsText text) {
    return PresetsStorage{.read = [text]() -> std::expected<PresetsText, std::string> { return text; },
                          .write = [](const PresetsText&) -> std::expected<void, std::string> { return {}; }};
}

const std::string ProjectPresets = R"({
  "version": 6,
  "configurePresets": [
    {"name": "debug", "binaryDir": "${sourceDir}/build/debug"},
    {"name": "release", "binaryDir": "${sourceDir}/build/release"}
  ],
  "buildPresets": [{"name": "debug", "configurePreset": "debug"}]
})";

const std::string UserPresets = R"({
  "version": 6,
  "configurePresets": [{"name": "mine", "inherits": "debug"}],
  "testPresets": [{"name": "mine", "configurePreset": "mine"}]
})";

}  // namespace

TEST_F(ReadToolsTest, ProjectGivesThePendingProjectWithTheChangedTarget) {
    load();
    rename_core_to_base();

    const auto pending = read_project(*editing.session());

    EXPECT_EQ(names(pending.project), (std::vector<std::string>{"app", "base"}));
    EXPECT_EQ(pending.changed_targets, (std::set<std::string, std::less<>>{"base"}));
    EXPECT_EQ(pending.project.directories().size(), 1U);
}

TEST_F(ReadToolsTest, ProjectGivesTheProjectNameAndTargetTheAliasesOfTheTarget) {
    load();
    ASSERT_TRUE(TargetTools{*editing.session()}
                    .add_value("core", SettingCategory::Aliases, "MyEngine::core", Visibility::None)
                    .has_value());

    const auto pending = read_project(*editing.session());
    const auto core = read_target(pending, "core");

    EXPECT_EQ(pending.project.name(), "MyEngine");
    EXPECT_EQ(pending.project.aliases(), (Project::Aliases{{"MyEngine::core", "core"}}));
    ASSERT_TRUE(core.has_value());
    EXPECT_EQ(values(core->declared.aliases), (std::vector<std::string>{"MyEngine::core"}));
}

TEST_F(ReadToolsTest, TargetOfAnUnknownNameIsRefused) {
    load();

    const auto target = read_target(editing.session()->pending(), "missing");

    ASSERT_FALSE(target.has_value());
    EXPECT_EQ(target.error(), "Unknown target missing");
}

TEST_F(ReadToolsTest, TargetGivesItsDeclaredAndEffectiveSettings) {
    load();
    rename_core_to_base();

    const auto target = read_target(editing.session()->pending(), "base");

    ASSERT_TRUE(target.has_value());
    EXPECT_EQ(target->name, "base");
    EXPECT_EQ(values(target->declared.compile_definitions), (std::vector<std::string>{"CORE"}));
    ASSERT_TRUE(target->effective.has_value());
    EXPECT_EQ(values(target->effective->compile_definitions), (std::vector<std::string>{"CORE", "CORE_EXTRA"}));
}

TEST_F(ReadToolsTest, VariablesFlagTheEntryWithAPendingValue) {
    load();
    ASSERT_TRUE(variables.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());

    const auto entries = read_variables(variables);

    ASSERT_EQ(entries.size(), 2U);
    EXPECT_EQ(entries[0].entry.name, "CMAKE_BUILD_TYPE");
    EXPECT_EQ(entries[0].entry.value, "Release");
    EXPECT_TRUE(entries[0].pending);
    EXPECT_EQ(entries[1].entry.name, "OPT");
    EXPECT_EQ(entries[1].entry.value, "OFF");
    EXPECT_FALSE(entries[1].pending);
}

TEST(ReadPresets, NamesPerKindComeFromBothFiles) {
    const auto names = read_preset_names(memory_storage(ProjectPresets), memory_storage(UserPresets));

    ASSERT_TRUE(names.has_value());
    EXPECT_EQ(names->at(PresetKind::Configure), (std::vector<std::string>{"debug", "release", "mine"}));
    EXPECT_EQ(names->at(PresetKind::Build), (std::vector<std::string>{"debug"}));
    EXPECT_EQ(names->at(PresetKind::Test), (std::vector<std::string>{"mine"}));
    EXPECT_TRUE(names->at(PresetKind::Package).empty());
    EXPECT_TRUE(names->at(PresetKind::Workflow).empty());
}

TEST(ReadPresets, NoFileGivesNoName) {
    const auto names = read_preset_names(memory_storage(std::nullopt), memory_storage(std::nullopt));

    ASSERT_TRUE(names.has_value());
    EXPECT_TRUE(names->at(PresetKind::Configure).empty());
}

TEST(ReadPresets, PresetGivesItsJsonObjectFromEitherFile) {
    const auto debug = read_preset(memory_storage(ProjectPresets), memory_storage(UserPresets), PresetKind::Configure,
                                   "debug");
    const auto mine = read_preset(memory_storage(ProjectPresets), memory_storage(UserPresets), PresetKind::Test,
                                  "mine");

    ASSERT_TRUE(debug.has_value());
    EXPECT_EQ(*debug, Json::parse(R"({"name": "debug", "binaryDir": "${sourceDir}/build/debug"})"));
    ASSERT_TRUE(mine.has_value());
    EXPECT_EQ(*mine, Json::parse(R"({"name": "mine", "configurePreset": "mine"})"));
}

TEST(ReadPresets, UnknownPresetIsRefused) {
    const auto preset = read_preset(memory_storage(ProjectPresets), memory_storage(UserPresets), PresetKind::Build,
                                    "release");

    ASSERT_FALSE(preset.has_value());
    EXPECT_EQ(preset.error(), "Unknown preset release");
}

TEST(ReadPresets, InvalidFileIsRefusedWithItsName) {
    const auto names = read_preset_names(memory_storage(ProjectPresets), memory_storage(std::string{"{"}));

    ASSERT_FALSE(names.has_value());
    EXPECT_TRUE(names.error().starts_with("CMakeUserPresets.json: ")) << names.error();
}

TEST_F(ReadToolsTest, StateWithNothingLoaded) {
    const auto state = read_state(std::nullopt, false, editing.session(), editing.stack(), variables);

    EXPECT_EQ(state, ToolsState{});
}

TEST_F(ReadToolsTest, StateOfAReadOnlyProject) {
    load(true);

    const auto state = read_state(SourceFolder, true, editing.session(), editing.stack(), variables);

    EXPECT_TRUE(state.loaded);
    EXPECT_TRUE(state.read_only);
    EXPECT_EQ(state.source_folder, SourceFolder);
    EXPECT_FALSE(state.target_edits_pending);
}

TEST_F(ReadToolsTest, StateAfterEditsGivesBothPendingAndTheUndoTextOfTheLastEdit) {
    load();
    rename_core_to_base();
    ASSERT_TRUE(variables.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());

    const auto state = read_state(SourceFolder, false, editing.session(), editing.stack(), variables);

    EXPECT_EQ(state, (ToolsState{.loaded = true,
                                 .read_only = false,
                                 .source_folder = SourceFolder,
                                 .target_edits_pending = true,
                                 .variable_values_pending = true,
                                 .undo_text = "Set CMAKE_BUILD_TYPE",
                                 .redo_text = ""}));

    editing.stack().undo();
    const auto undone = read_state(SourceFolder, false, editing.session(), editing.stack(), variables);
    EXPECT_FALSE(undone.variable_values_pending);
    EXPECT_EQ(undone.undo_text, "Rename target");
    EXPECT_EQ(undone.redo_text, "Set CMAKE_BUILD_TYPE");
}
