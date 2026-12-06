#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/option_tool_calls.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/preset_commands.h"
#include "tool/project_editing.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using ai::AiTool;
using ai::ToolResult;

namespace {

// No presets file: the option tools never read nor write one.
tool::PresetsStorage no_presets(const std::filesystem::path&) {
    return {.read = []() -> std::expected<tool::PresetsText, std::string> { return tool::PresetsText{}; },
            .write = [](const tool::PresetsText&) -> std::expected<void, std::string> { return {}; }};
}

// A project of one directory that declares the editable option ENABLE_SAN.
model::Project project_with_an_option() {
    std::vector<model::DeclaredOption> options{
        {.name = "ENABLE_SAN", .help = "Sanitizers", .file = "CMakeLists.txt", .line = 3, .editable = true}};
    return model::Project{{model::Directory{.source_path = "."}}, {}, {}, "demo", {}, options};
}

// The option tools of option_ai_tools(), called on a loaded project.
class OptionToolCallsTest : public ::testing::Test {
protected:
    OptionToolCallsTest() {
        tools.loaded({.kind = tool::LoadKind::Open, .project = project_with_an_option(), .source_folder = "/demo"});
    }

    ToolResult call(std::string_view name, std::string_view arguments) {
        const auto all = ai::option_ai_tools();
        const auto found = std::ranges::find(all, name, [](const AiTool& tool) { return tool.definition.name; });
        if (found == all.end()) {
            return std::unexpected("No tool " + std::string{name});
        }
        return ai::call_tool(*found, tools, arguments);
    }

    [[nodiscard]] std::optional<model::DeclaredOption> option(std::string_view name) const {
        return tools.project().value().project.find_option(name);
    }

    tool::ProjectTools tools{tool::ProjectToolsCallbacks{}, no_presets};
};

}  // namespace

TEST_F(OptionToolCallsTest, CreateOptionWithoutDefaultOnDeclaresTheOptionOff) {
    EXPECT_EQ(call("create_option", R"({"name":"USE_X","help":"Use X"})"), "OK");

    ASSERT_TRUE(option("USE_X").has_value());
    EXPECT_EQ(option("USE_X")->help, "Use X");
    EXPECT_FALSE(option("USE_X")->default_on);
}

TEST_F(OptionToolCallsTest, CreateOptionWithDefaultOnDeclaresTheOptionOn) {
    EXPECT_EQ(call("create_option", R"({"name":"USE_X","help":"Use X","default_on":true})"), "OK");

    ASSERT_TRUE(option("USE_X").has_value());
    EXPECT_TRUE(option("USE_X")->default_on);
}

TEST_F(OptionToolCallsTest, EditOptionWithoutNewNameKeepsTheNameAndChangesTheHelpAndTheDefault) {
    EXPECT_EQ(call("edit_option", R"({"name":"ENABLE_SAN","help":"Address sanitizer","default_on":true})"), "OK");

    ASSERT_TRUE(option("ENABLE_SAN").has_value());
    EXPECT_EQ(option("ENABLE_SAN")->help, "Address sanitizer");
    EXPECT_TRUE(option("ENABLE_SAN")->default_on);
}

TEST_F(OptionToolCallsTest, EditOptionWithNewNameRenamesTheOption) {
    EXPECT_EQ(call("edit_option", R"({"name":"ENABLE_SAN","new_name":"USE_SAN","help":"San","default_on":false})"),
              "OK");

    EXPECT_FALSE(option("ENABLE_SAN").has_value());
    ASSERT_TRUE(option("USE_SAN").has_value());
    EXPECT_EQ(option("USE_SAN")->help, "San");
}

TEST_F(OptionToolCallsTest, DeleteOptionRemovesTheOption) {
    EXPECT_EQ(call("delete_option", R"({"name":"ENABLE_SAN"})"), "OK");

    EXPECT_FALSE(option("ENABLE_SAN").has_value());
}

TEST_F(OptionToolCallsTest, DeleteOptionOfAnUnknownOptionGivesTheRefusalOfProjectToolsAndChangesNothing) {
    const auto options = tools.project().value().project.options();

    const auto result = call("delete_option", R"({"name":"MISSING"})");

    const auto expected = tools.delete_option("MISSING");
    ASSERT_FALSE(expected.has_value());
    EXPECT_EQ(result, std::unexpected(expected.error()));
    EXPECT_EQ(tools.project().value().project.options(), options);
}

// A1: an option created, renamed and turned ON, then deleted.
TEST_F(OptionToolCallsTest, AnOptionIsCreatedRenamedThenDeleted) {
    EXPECT_EQ(call("create_option", R"({"name":"USE_X","help":"Use X"})"), "OK");
    EXPECT_FALSE(option("USE_X")->default_on);

    EXPECT_EQ(call("edit_option", R"({"name":"USE_X","new_name":"USE_Y","help":"Use Y","default_on":true})"), "OK");
    EXPECT_FALSE(option("USE_X").has_value());
    ASSERT_TRUE(option("USE_Y").has_value());
    EXPECT_EQ(option("USE_Y")->help, "Use Y");
    EXPECT_TRUE(option("USE_Y")->default_on);

    EXPECT_EQ(call("delete_option", R"({"name":"USE_Y"})"), "OK");
    EXPECT_FALSE(option("USE_Y").has_value());
}
