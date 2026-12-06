// The tools that the panels of the main window need beyond the single edits: the removal of several values of a
// target as one command, and the Cancel of the Variables panel.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "tool/project_editing.h"
#include "tool/project_tools.h"
#include "project_tools_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using namespace agentic_cmake::tool::project_tools_test;

namespace {

// app has the compile definitions A, B and C.
Project project_with_definitions() {
    auto project = sample_project();
    auto app = project.targets()[0];
    app.declared.compile_definitions = {{.value = "A", .visibility = Visibility::Private},
                                        {.value = "B", .visibility = Visibility::Private},
                                        {.value = "C", .visibility = Visibility::Private}};
    return Project{project.directories(), {app}};
}

std::vector<std::string> definitions(const ProjectTools& tools) {
    const auto app = tools.target("app").value();
    std::vector<std::string> values;
    for (const auto& value : app.declared.compile_definitions) {
        values.push_back(value.value);
    }
    return values;
}

struct ProjectToolsPanelTest : ::testing::Test {
    MemoryPresets files;
    Calls calls;
    ProjectTools tools{calls.callbacks(), files.factory()};

    ProjectToolsPanelTest() {
        tools.loaded({.kind = LoadKind::Open,
                      .project = project_with_definitions(),
                      .source_folder = "/demo",
                      .cache_entries = sample_entries()});
    }
};

TEST_F(ProjectToolsPanelTest, RemoveValuesRemovesSeveralValuesAsOneCommand) {
    const std::vector<ValueRef> values{{SettingCategory::CompileDefinitions, 0},
                                       {SettingCategory::CompileDefinitions, 2}};

    ASSERT_TRUE(tools.remove_values("app", values).has_value());

    EXPECT_EQ(definitions(tools), (std::vector<std::string>{"B"}));
    EXPECT_EQ(tools.state().undo_text, "Remove values");
    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(definitions(tools), (std::vector<std::string>{"A", "B", "C"}));
    EXPECT_EQ(tools.state().undo_text, "");
}

TEST_F(ProjectToolsPanelTest, RemoveValuesOfAnUnknownTargetIsRefusedAndPushesNothing) {
    const auto removed = tools.remove_values("missing", {{SettingCategory::CompileDefinitions, 0}});

    ASSERT_FALSE(removed.has_value());
    EXPECT_EQ(removed.error(), "Unknown target missing");
    EXPECT_EQ(tools.state().undo_text, "");
}

TEST_F(ProjectToolsPanelTest, RemoveValuesWithAnIndexOutOfRangeIsRefusedAndRemovesNothing) {
    const auto removed = tools.remove_values(
        "app", {{SettingCategory::CompileDefinitions, 0}, {SettingCategory::CompileDefinitions, 5}});

    EXPECT_FALSE(removed.has_value());
    EXPECT_EQ(definitions(tools), (std::vector<std::string>{"A", "B", "C"}));
    EXPECT_EQ(tools.state().undo_text, "");
}

TEST_F(ProjectToolsPanelTest, CancelVariablesUndoesTheVariableEditsSinceTheLastConfigure) {
    ASSERT_TRUE(tools.add_value("app", SettingCategory::CompileOptions, "-g", Visibility::Private).has_value());
    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "Release").has_value());
    ASSERT_TRUE(tools.set_variable("CMAKE_BUILD_TYPE", "MinSizeRel").has_value());

    ASSERT_TRUE(tools.cancel_variables().has_value());

    EXPECT_FALSE(tools.state().variable_values_pending);
    EXPECT_FALSE(tools.variables().value().front().pending);
    EXPECT_EQ(tools.state().undo_text, "Add value");
    EXPECT_EQ(tools.state().redo_text, "Set CMAKE_BUILD_TYPE");
}

TEST_F(ProjectToolsPanelTest, CancelVariablesWithoutPendingValueChangesNothingAndSucceeds) {
    const auto before = tools.state();

    EXPECT_TRUE(tools.cancel_variables().has_value());

    EXPECT_EQ(tools.state(), before);
}

}  // namespace
