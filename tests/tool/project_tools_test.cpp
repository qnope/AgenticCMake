#include <gtest/gtest.h>

#include <expected>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "temp_folder.h"
#include "tool/condition_edits.h"
#include "tool/new_project.h"
#include "tool/project_editing.h"
#include "tool/project_tools.h"
#include "project_tools_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using namespace agentic_cmake::tool::project_tools_test;
using agentic_cmake::cmake::CacheEntry;
using agentic_cmake::presets::PresetKind;

namespace {

struct ProjectToolsTest : ::testing::Test {
    MemoryPresets files{.texts = {{"/demo/CMakePresets.json", PresetsJson}}};
    Calls calls;
    ProjectTools tools{calls.callbacks(), files.factory()};

    void load(LoadKind kind = LoadKind::Open, bool read_only = false) {
        tools.loaded({.kind = kind,
                      .project = sample_project(),
                      .source_folder = "/demo",
                      .read_only = read_only,
                      .cache_entries = sample_entries()});
    }

    [[nodiscard]] std::vector<std::string> preset_names() const {
        return tools.presets().value().at(PresetKind::Configure);
    }
};

TEST_F(ProjectToolsTest, WithNoProjectLoadedEveryModifyingToolIsRefusedAndChangesNothing) {
    const auto before = tools.state();

    for (const auto& [tool, result] : run_every_modifying_tool(tools)) {
        ASSERT_FALSE(result.has_value()) << tool;
        EXPECT_EQ(result.error(), "No project is loaded.") << tool;
    }
    EXPECT_EQ(tools.state(), before);
    EXPECT_TRUE(calls.reconfigures.empty());
    EXPECT_EQ(calls.presets_changes, 0);
}

TEST_F(ProjectToolsTest, WithAReadOnlyProjectEveryModifyingToolIsRefusedAndChangesNothing) {
    load(LoadKind::Open, true);
    const auto before = tools.state();

    for (const auto& [tool, result] : run_every_modifying_tool(tools)) {
        ASSERT_FALSE(result.has_value()) << tool;
        EXPECT_EQ(result.error(), "The project is read-only.") << tool;
    }
    EXPECT_EQ(tools.state(), before);
    EXPECT_TRUE(calls.reconfigures.empty());
    EXPECT_EQ(files.texts.at("/demo/CMakePresets.json"), PresetsJson);
}

TEST_F(ProjectToolsTest, WithAReadOnlyProjectTheReadToolsStillAnswer) {
    load(LoadKind::Open, true);

    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app"}));
    EXPECT_EQ(tools.target("app").value().name, "app");
    EXPECT_EQ(tools.variables().value().size(), 1U);
    EXPECT_EQ(preset_names(), (std::vector<std::string>{"debug"}));
    EXPECT_TRUE(tools.preset(PresetKind::Configure, "debug").has_value());
    EXPECT_TRUE(tools.state().loaded);
    EXPECT_TRUE(tools.state().read_only);
    EXPECT_EQ(tools.state().source_folder, "/demo");
}

TEST_F(ProjectToolsTest, UndoAndRedoWithAnEmptyStackAreRefused) {
    load();

    EXPECT_EQ(tools.undo(), (std::unexpected{std::string{"Nothing to undo"}}));
    EXPECT_EQ(tools.redo(), (std::unexpected{std::string{"Nothing to redo"}}));
}

TEST_F(ProjectToolsTest, UndoUndoesATargetAVariableAndAPresetEditInReverseOrder) {
    load();
    ASSERT_TRUE(tools.create_target({.name = "util", .type = TargetType::StaticLibrary}).has_value());
    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(tools.add_preset(PresetKind::Configure, "ci").has_value());

    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(preset_names(), (std::vector<std::string>{"debug"}));
    EXPECT_TRUE(tools.state().variable_values_pending);

    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_FALSE(tools.state().variable_values_pending);
    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app", "util"}));

    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app"}));
    EXPECT_EQ(tools.state().undo_text, "");
}

TEST_F(ProjectToolsTest, RedoRedoesTheUndoneEdit) {
    load();
    ASSERT_TRUE(tools.add_preset(PresetKind::Configure, "ci").has_value());
    ASSERT_TRUE(tools.undo().has_value());

    ASSERT_TRUE(tools.redo().has_value());

    EXPECT_EQ(preset_names(), (std::vector<std::string>{"debug", "ci"}));
}

TEST_F(ProjectToolsTest, ApplyAndCancelWithoutPendingEditsChangeNothingAndSucceed) {
    load();
    const auto before = tools.state();

    EXPECT_TRUE(tools.apply().has_value());
    EXPECT_TRUE(tools.cancel().has_value());

    EXPECT_TRUE(calls.reconfigures.empty());
    EXPECT_EQ(tools.state(), before);
}

TEST_F(ProjectToolsTest, CancelUndoesThePendingTargetEdits) {
    load();
    ASSERT_TRUE(tools.create_target({.name = "util", .type = TargetType::StaticLibrary}).has_value());
    ASSERT_TRUE(tools.delete_target("app").has_value());

    ASSERT_TRUE(tools.cancel().has_value());

    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app"}));
    EXPECT_FALSE(tools.state().target_edits_pending);
    EXPECT_EQ(tools.state().redo_text, "New target");
}

TEST_F(ProjectToolsTest, ConfigureVariablesRunsTheReconfigureWithThePendingValues) {
    load();
    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());

    ASSERT_TRUE(tools.configure_variables().has_value());

    ASSERT_EQ(calls.reconfigures.size(), 1U);
    ASSERT_EQ(calls.reconfigures[0].size(), 1U);
    EXPECT_EQ(calls.reconfigures[0][0].value, "Release");
}

TEST_F(ProjectToolsTest, OpeningAProjectAgainClearsTheStack) {
    load();
    ASSERT_TRUE(tools.create_target({.name = "util", .type = TargetType::StaticLibrary}).has_value());

    load(LoadKind::Open);

    EXPECT_EQ(tools.state().undo_text, "");
    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app"}));
}

TEST_F(ProjectToolsTest, AReconfiguredProjectKeepsTheStack) {
    load();
    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());

    load(LoadKind::Reconfigure);

    EXPECT_EQ(tools.state().undo_text, "Set CMAKE_BUILD_TYPE");
}

TEST_F(ProjectToolsTest, ThePendingListenersAreCalledWhenThePendingProjectChanges) {
    int changes = 0;
    tools.add_pending_listener([&changes] { ++changes; });
    load();
    const auto after_load = changes;

    ASSERT_TRUE(tools.create_target({.name = "util", .type = TargetType::StaticLibrary}).has_value());

    EXPECT_GE(after_load, 1);
    EXPECT_EQ(changes, after_load + 1);
}

TEST_F(ProjectToolsTest, TheStackListenersAreCalledWhenTheUndoTextChanges) {
    load();
    int changes = 0;
    tools.add_stack_listener([&changes] { ++changes; });

    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());

    EXPECT_EQ(changes, 1);
}

TEST_F(ProjectToolsTest, NewProjectWithABadNameIsRefusedWithTheMessageOfTheCheck) {
    const auto parent = agentic_cmake::tests::process_temp_folder();
    const auto expected = check_new_project("bad name", parent);

    EXPECT_EQ(tools.new_project("bad name", parent), (std::unexpected{expected.error()}));
    load(LoadKind::Open, true);
    EXPECT_EQ(tools.new_project("bad name", parent), (std::unexpected{expected.error()}));
}

TEST_F(ProjectToolsTest, TheConditionAndOptionToolsPushTheirCommandOnTheStack) {
    load();
    const agentic_cmake::cmake::BlockCondition opt{.option = agentic_cmake::cmake::OptionTerm{.name = "OPT"}};

    ASSERT_TRUE(tools.create_option({.name = "OPT", .help = ""}).has_value());
    EXPECT_EQ(tools.state().undo_text, "Create option OPT");
    ASSERT_TRUE(tools.set_condition("app", SettingCategory::Sources, 0, {.block = NewBlock{opt}}).has_value());
    EXPECT_EQ(tools.state().undo_text, "Set condition");
    EXPECT_EQ(tools.project().value().project.find_target("app")->chains.size(), 1U);
    ASSERT_TRUE(tools.edit_option("OPT", {.name = "OPT", .help = "Help"}).has_value());
    EXPECT_EQ(tools.state().undo_text, "Edit option OPT");
    ASSERT_TRUE(tools.delete_option("OPT").has_value());
    EXPECT_EQ(tools.state().undo_text, "Delete option OPT");
    EXPECT_EQ(tools.set_directory_condition(".", opt),
              (std::unexpected{set_directory_condition(tools.project().value(), ".", opt).error()}));
    EXPECT_EQ(tools.state().undo_text, "Delete option OPT");

    for (int undo = 0; undo < 4; ++undo) {
        ASSERT_TRUE(tools.undo().has_value());
    }
    EXPECT_TRUE(tools.project().value().project.options().empty());
    EXPECT_TRUE(tools.project().value().project.find_target("app")->chains.empty());
}

TEST(ProjectToolsCheck, CheckNewProjectGivesTheMessageOfTheCheck) {
    for (const auto* name : {"", "bad name", "a/b"}) {
        const auto expected = check_new_project(name, "/any/parent");

        EXPECT_EQ(ProjectTools::check_new_project(name, "/any/parent"), expected) << name;
    }
}

}  // namespace
