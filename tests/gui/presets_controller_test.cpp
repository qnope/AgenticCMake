#include <algorithm>
#include <expected>
#include <memory>
#include <optional>
#include <filesystem>
#include <map>
#include <string>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include "gui/cache_variable_dialog.h"
#include "gui/preset_details_panel.h"
#include "gui/presets_controller.h"
#include "model/preset_details_rows.h"
#include "model/project.h"
#include "presets/preset_edits.h"
#include "tool/preset_commands.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using presets::PresetKind;

namespace {

const std::string PresetsJson = R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "debug",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug"
      }
    }
  ]
}
)";

// Headless: the controller is not created; it wires the hooks to the Presets panel and its details panel, as here.
struct PresetEditHooksTest : testing::Test {
    PresetEditHooksTest() {
        tools.loaded({.kind = tool::LoadKind::Open,
                      .project = model::Project{{model::Directory{.source_path = "."}}, {}},
                      .source_folder = "/demo"});
    }

    tool::PresetsStorageFactory memory_files() {
        return [this](const std::filesystem::path& file) {
            return tool::PresetsStorage{
                .read = [this, file]() -> std::expected<tool::PresetsText, std::string> {
                    const auto found = files.find(file);
                    return found == files.end() ? tool::PresetsText{} : found->second;
                },
                .write = [this, file](const tool::PresetsText& text) -> std::expected<void, std::string> {
                    files[file] = text;
                    return {};
                }};
        };
    }

    [[nodiscard]] std::vector<std::string> configure_presets() const {
        return tools.presets().value().at(PresetKind::Configure);
    }

    std::map<std::filesystem::path, tool::PresetsText> files{{"/demo/CMakePresets.json", PresetsJson}};
    std::vector<std::string> errors;
    tool::ProjectTools tools{{}, memory_files()};
    gui::PresetEditHooks hooks =
        gui::preset_edit_hooks(tools, [this](const std::string& error) { errors.push_back(error); });
};

}  // namespace

TEST_F(PresetEditHooksTest, AddingAPresetGoesThroughTheToolsAndIsUndoneByThem) {
    hooks.add(PresetKind::Configure, "ci");

    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"debug", "ci"}));
    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"debug"}));
    EXPECT_TRUE(errors.empty());
}

TEST_F(PresetEditHooksTest, RenamingRemovingAndChangingAFieldGoThroughTheTools) {
    hooks.rename(PresetKind::Configure, "debug", "dev");
    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"dev"}));

    hooks.set_field({.kind = PresetKind::Configure, .preset = "dev", .path = {"binaryDir"}, .value = "out"});
    EXPECT_EQ(tools.preset(PresetKind::Configure, "dev").value().value("binaryDir", ""), "out");

    hooks.remove(PresetKind::Configure, "dev");
    EXPECT_TRUE(configure_presets().empty());

    ASSERT_TRUE(tools.undo().has_value());
    ASSERT_TRUE(tools.undo().has_value());
    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(configure_presets(), (std::vector<std::string>{"debug"}));
}

TEST_F(PresetEditHooksTest, ARefusedEditGivesItsMessage) {
    hooks.add(PresetKind::Configure, "debug");

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_FALSE(errors.front().empty());
    EXPECT_EQ(tools.state().undo_text, "");
}

namespace {

presets::Json cache_variables(const tool::ProjectTools& tools) {
    return tools.preset(PresetKind::Configure, "debug").value().value("cacheVariables", presets::Json::object());
}

}  // namespace

TEST_F(PresetEditHooksTest, OkInAddModeAddsTheCacheVariableThroughTheTools) {
    EXPECT_TRUE(hooks.set_cache_variable(gui::cache_variable_change("debug", "", {"MY_FLAG", "BOOL", "ON"})));

    EXPECT_EQ(cache_variables(tools)["MY_FLAG"], (presets::Json{{"type", "BOOL"}, {"value", "ON"}}));
    EXPECT_EQ(tools.state().undo_text, "Add cache variable MY_FLAG");
    EXPECT_TRUE(errors.empty());
}

TEST_F(PresetEditHooksTest, OkInEditModeEditsTheCacheVariableAndWritesNoTypeForAnEmptyType) {
    EXPECT_TRUE(hooks.set_cache_variable(
        gui::cache_variable_change("debug", "CMAKE_BUILD_TYPE", {"CMAKE_BUILD_TYPE", "", "Release"})));

    EXPECT_EQ(cache_variables(tools)["CMAKE_BUILD_TYPE"], "Release");
    EXPECT_EQ(tools.state().undo_text, "Edit cache variable CMAKE_BUILD_TYPE");
    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(cache_variables(tools)["CMAKE_BUILD_TYPE"], "Debug");
}

TEST_F(PresetEditHooksTest, OkWithAnotherNameRenamesTheCacheVariable) {
    EXPECT_TRUE(hooks.set_cache_variable(
        gui::cache_variable_change("debug", "CMAKE_BUILD_TYPE", {"MY_TYPE", "STRING", "Debug"})));

    EXPECT_EQ(cache_variables(tools),
              (presets::Json{{"MY_TYPE", presets::Json{{"type", "STRING"}, {"value", "Debug"}}}}));
    EXPECT_EQ(tools.state().undo_text, "Rename cache variable CMAKE_BUILD_TYPE to MY_TYPE");
}

TEST_F(PresetEditHooksTest, ARefusedCacheVariableEditIsNotAcceptedAndGivesItsMessage) {
    EXPECT_FALSE(hooks.set_cache_variable(gui::cache_variable_change("debug", "UNKNOWN", {"OTHER", "", "1"})));

    ASSERT_EQ(errors.size(), 1U);
    EXPECT_FALSE(errors.front().empty());
    EXPECT_EQ(tools.state().undo_text, "");
}

TEST_F(PresetEditHooksTest, RemoveRemovesTheCacheVariableThroughTheTools) {
    hooks.remove_cache_variable("debug", "CMAKE_BUILD_TYPE");

    EXPECT_FALSE(cache_variables(tools).contains("CMAKE_BUILD_TYPE"));
    EXPECT_EQ(tools.state().undo_text, "Remove cache variable CMAKE_BUILD_TYPE");
    EXPECT_TRUE(errors.empty());
}

TEST(CacheVariableChange, AnEmptyTypeIsNoTypeAndTheOldNameIsKept) {
    const auto change = gui::cache_variable_change("debug", "OLD", {"NEW", "", "1"});
    EXPECT_EQ(change.preset, "debug");
    EXPECT_EQ(change.old_name, "OLD");
    EXPECT_EQ(change.variable.name, "NEW");
    EXPECT_EQ(change.variable.type, std::nullopt);
    EXPECT_EQ(change.variable.value, "1");
    EXPECT_EQ(gui::cache_variable_change("debug", "", {"A", "BOOL", "ON"}).variable.type,
              std::optional<std::string>{"BOOL"});
}

namespace {

const std::vector<cmake::CacheEntry> LoadedCache{{.name = "MY_OPTION", .type = "STRING", .value = "a"}};

// The rows of the configure preset `debug` inheriting `base`, and its cacheVariables row.
struct CacheRows {
    CacheRows()
        : root{model::preset_details_rows(
              {presets::Preset{.name = "base",
                               .fields = {{"name", "base"},
                                          {"cacheVariables", {{"INHERITED", {{"type", "BOOL"}, {"value", "ON"}}}}}}},
               presets::Preset{.name = "debug",
                               .fields = {{"name", "debug"}, {"inherits", "base"}, {"cacheVariables", {{"X", true}}}}}},
              PresetKind::Configure, "debug")} {}

    [[nodiscard]] const model::PresetDetailsNode& section() const { return *root->children().back(); }
    [[nodiscard]] const model::PresetDetailsNode& variable(std::size_t position) const {
        return *section().children().at(position);
    }

    std::unique_ptr<model::PresetDetailsNode> root;
};

}  // namespace

TEST(CacheVariableForm, AddOnTheCacheVariablesRowGivesAnEmptyFormWithTheLoadedCache) {
    const CacheRows rows;
    const auto form = gui::cache_variable_form(rows.section(), LoadedCache);
    EXPECT_EQ(form.fields(), (gui::CacheVariableFields{}));
    EXPECT_TRUE(form.name_editable());
    EXPECT_TRUE(std::ranges::contains(form.name_suggestions(), std::string{"MY_OPTION"}));
}

TEST(CacheVariableForm, EditOfAnOwnVariableGivesItsFieldsAndAnEditableName) {
    const CacheRows rows;
    const auto form = gui::cache_variable_form(rows.variable(0), LoadedCache);
    EXPECT_EQ(form.fields(), (gui::CacheVariableFields{"X", "", "TRUE"}));
    EXPECT_TRUE(form.name_editable());
    EXPECT_TRUE(std::ranges::contains(form.name_suggestions(), std::string{"MY_OPTION"}));
}

TEST(CacheVariableForm, EditOfAnInheritedVariableGivesItsFieldsAndAFixedName) {
    const CacheRows rows;
    const auto form = gui::cache_variable_form(rows.variable(1), LoadedCache);
    EXPECT_EQ(form.fields(), (gui::CacheVariableFields{"INHERITED", "BOOL", "ON"}));
    EXPECT_FALSE(form.name_editable());
}

TEST(CacheVariableForm, AddFromAVariableRowGivesAnEmptyForm) {
    const CacheRows rows;
    EXPECT_EQ(gui::cache_variable_form(rows.variable(0), LoadedCache, model::CacheVariableAction::Add).fields(),
              (gui::CacheVariableFields{}));
}

TEST(ConfigureAgain, WithAnActivePresetConfiguresWithThePreset) {
    const auto again = gui::configure_again("debug", "/demo", "/demo/build-debug");
    ASSERT_TRUE(std::holds_alternative<gui::ConfigureWithPreset>(again));
    EXPECT_EQ(std::get<gui::ConfigureWithPreset>(again).name, "debug");
}

TEST(ConfigureAgain, WithoutActivePresetConfiguresTheSourceIntoTheCurrentBuildFolder) {
    const auto again = gui::configure_again("", "/demo", "/demo/build");
    ASSERT_TRUE(std::holds_alternative<gui::ConfigureIntoBuild>(again));
    EXPECT_EQ(std::get<gui::ConfigureIntoBuild>(again),
              (gui::ConfigureIntoBuild{.source = "/demo", .build = "/demo/build"}));
}
