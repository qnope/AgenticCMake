#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <string>
#include <vector>

#include "../tool/project_tools_test_helpers.h"
#include "ai/ai_tool.h"
#include "ai/edit_tool_calls.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using namespace agentic_cmake::tool::project_tools_test;
using ai::ToolResult;

namespace {

const std::string NoArgument = "{}";

// The tool `name` of edit_ai_tools(); fails the test when there is none.
ai::AiTool edit_tool(const std::string& name) {
    const auto tools = ai::edit_ai_tools();
    const auto found = std::ranges::find(tools, name, [](const ai::AiTool& tool) { return tool.definition.name; });
    EXPECT_NE(found, tools.end()) << name;
    return found == tools.end() ? ai::AiTool{} : *found;
}

struct EditToolCallsTest : ::testing::Test {
    MemoryPresets files{.texts = {{"/demo/CMakePresets.json", PresetsJson}}};
    Calls calls;
    tool::ProjectTools tools{calls.callbacks(), files.factory()};

    void load(bool read_only = false) {
        tools.loaded({.project = sample_project(),
                      .source_folder = "/demo",
                      .read_only = read_only,
                      .cache_entries = sample_entries()});
    }

    ToolResult call(const std::string& name, const std::string& arguments = NoArgument) {
        return ai::call_tool(edit_tool(name), tools, arguments);
    }

    void create_util() {
        ASSERT_TRUE(tools.create_target({.name = "util", .type = TargetType::StaticLibrary}).has_value());
    }

    void set_build_type() {
        ASSERT_EQ(call("set_variable", R"({"name":"CMAKE_BUILD_TYPE","value":"Release"})"), "OK");
    }

    [[nodiscard]] tool::VariableEntry build_type() const { return tools.variables().value().at(0); }
};

}  // namespace

// B53
TEST_F(EditToolCallsTest, CancelUndoesThePendingTargetEdits) {
    load();
    create_util();

    EXPECT_EQ(call("cancel"), "OK");

    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app"}));
}

// B53, A1
TEST_F(EditToolCallsTest, UndoAndRedoWithAnEmptyStackAreRefusedWithTheMessageOfProjectTools) {
    load();

    EXPECT_EQ(call("undo"), std::unexpected("Nothing to undo"));
    EXPECT_EQ(call("redo"), std::unexpected("Nothing to redo"));
}

// B53
TEST_F(EditToolCallsTest, UndoAndRedoUndoThenRedoTheLastEdit) {
    load();
    create_util();

    EXPECT_EQ(call("undo"), "OK");
    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app"}));

    EXPECT_EQ(call("redo"), "OK");
    EXPECT_EQ(target_names(tools.project().value()), (std::vector<std::string>{"app", "util"}));
}

// B53, B55
TEST_F(EditToolCallsTest, TheRefusalOfProjectToolsIsTheResultOfEachToolWithNoArgument) {
    load(true);

    for (const auto* name : {"apply", "cancel", "undo", "redo", "configure_variables", "discard_variables",
                             "cancel_variables"}) {
        EXPECT_EQ(call(name), std::unexpected("The project is read-only.")) << name;
    }
    EXPECT_EQ(call("set_variable", R"({"name":"CMAKE_BUILD_TYPE","value":"Release"})"),
              std::unexpected("The project is read-only."));
}

// B54, A1
TEST_F(EditToolCallsTest, SetVariableMakesTheValuePending) {
    load();

    set_build_type();

    EXPECT_EQ(build_type().entry.value, "Release");
    EXPECT_TRUE(build_type().pending);
}

// B54
TEST_F(EditToolCallsTest, SetVariableNeedsANameAndAValue) {
    load();

    EXPECT_EQ(call("set_variable", R"({"value":"Release"})"), std::unexpected("Missing argument name"));
    EXPECT_EQ(call("set_variable", R"({"name":"CMAKE_BUILD_TYPE"})"), std::unexpected("Missing argument value"));
}

// B55
TEST_F(EditToolCallsTest, ConfigureVariablesReconfiguresWithThePendingValues) {
    load();
    set_build_type();

    EXPECT_EQ(call("configure_variables"), "OK");

    ASSERT_EQ(calls.reconfigures.size(), 1U);
    ASSERT_EQ(calls.reconfigures[0].size(), 1U);
    EXPECT_EQ(calls.reconfigures[0][0].value, "Release");
}

// B55
TEST_F(EditToolCallsTest, DiscardVariablesDropsThePendingValues) {
    load();
    set_build_type();

    EXPECT_EQ(call("discard_variables"), "OK");

    EXPECT_FALSE(tools.state().variable_values_pending);
    EXPECT_EQ(build_type().entry.value, "Debug");
}

// B55
TEST_F(EditToolCallsTest, CancelVariablesUndoesTheVariableEdits) {
    load();
    set_build_type();

    EXPECT_EQ(call("cancel_variables"), "OK");

    EXPECT_FALSE(tools.state().variable_values_pending);
    EXPECT_EQ(tools.state().undo_text, "");
}

// B56
TEST(EditToolDefinitionsTest, ApplyAndConfigureVariablesAreCalledOnlyWhenTheUserAsks) {
    EXPECT_NE(edit_tool("apply").definition.description.find("only when the user asked to apply"),
              std::string::npos);
    EXPECT_NE(edit_tool("configure_variables").definition.description.find("only when the user asked to configure"),
              std::string::npos);
}
