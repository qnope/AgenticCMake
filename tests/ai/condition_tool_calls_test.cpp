#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/condition_tool_calls.h"
#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/condition_edits.h"
#include "tool/preset_commands.h"
#include "tool/project_editing.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using ai::AiTool;
using ai::ToolResult;
using cmake::BlockCondition;
using cmake::ChainConditions;
using cmake::Configuration;
using cmake::ConfigurationTerm;
using cmake::OptionTerm;
using cmake::Platform;
using cmake::PlatformTerm;

namespace {

// No presets file: the condition tools never read nor write one.
tool::PresetsStorage no_presets(const std::filesystem::path&) {
    return {.read = []() -> std::expected<tool::PresetsText, std::string> { return tool::PresetsText{}; },
            .write = [](const tool::PresetsText&) -> std::expected<void, std::string> { return {}; }};
}

model::SettingValue unlocked(std::string value) {
    return {.value = std::move(value),
            .visibility = model::Visibility::Private,
            .call = {.file = "app/CMakeLists.txt"}};
}

BlockCondition windows() { return {.platform = PlatformTerm{.platforms = {Platform::Windows}}}; }
BlockCondition linux_platform() { return {.platform = PlatformTerm{.platforms = {Platform::Linux}}}; }
constexpr std::string_view TestsUnderEnableTests =
    R"({"directory":"tests","condition":{"option":{"name":"ENABLE_TESTS"}}})";

BlockCondition option(std::string name) { return {.option = OptionTerm{.name = std::move(name)}}; }

// `app` has three unlocked compile definitions; the option ENABLE_TESTS is declared; the directory `tests` has an
// editable condition.
model::Project sample_project() {
    model::Target app{.name = "app", .type = model::TargetType::Executable, .directory = 1, .editable = true};
    app.declared.compile_definitions = {unlocked("A"), unlocked("B"), unlocked("C")};
    return model::Project{
        {model::Directory{.source_path = ".", .subdirectories = {1, 2}, .condition_editable = true},
         model::Directory{.source_path = "app", .parent = 0, .targets = {"app"}, .condition_editable = true},
         model::Directory{.source_path = "tests", .parent = 0, .condition_editable = true}},
        {app},
        {},
        {},
        {},
        {model::DeclaredOption{.name = "ENABLE_TESTS", .file = "CMakeLists.txt", .editable = true}}};
}

// The condition tools of condition_ai_tools(), called on a loaded project. Their JSON schemas are built once, for the
// whole suite: building them takes more time than a call.
class ConditionToolCallsTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() { all_tools = ai::condition_ai_tools(); }

    ConditionToolCallsTest() {
        tools.loaded({.kind = tool::LoadKind::Open, .project = sample_project(), .source_folder = "/demo"});
    }

    ToolResult call(std::string_view name, std::string_view arguments) {
        const auto found =
            std::ranges::find(all_tools, name, [](const AiTool& tool) { return tool.definition.name; });
        if (found == all_tools.end()) {
            return std::unexpected("No tool " + std::string{name});
        }
        return ai::call_tool(*found, tools, arguments);
    }

    [[nodiscard]] model::Target app() const { return *tools.project().value().project.find_target("app"); }

    [[nodiscard]] model::SettingValue definition(std::size_t index) const {
        return app().declared.compile_definitions.at(index);
    }

    [[nodiscard]] std::optional<BlockCondition> tests_condition() const {
        return tools.project().value().project.directories().at(2).condition;
    }

    // `app` with one chain `if(WIN32)` holding A.
    void put_a_in_a_windows_block() {
        ASSERT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":0,)"
                                        R"("block":"new","condition":{"platform":{"platforms":["windows"]}}})"),
                  "OK");
    }

    static inline std::vector<AiTool> all_tools;
    tool::ProjectTools tools{tool::ProjectToolsCallbacks{}, no_presets};
};

}  // namespace

TEST_F(ConditionToolCallsTest, NewBlockWithAConditionPutsTheValueInANewBlockWithThisCondition) {
    put_a_in_a_windows_block();

    EXPECT_EQ(app().chains, (std::vector<ChainConditions>{{windows()}}));
    EXPECT_EQ(definition(0).branch, (model::ChainBranch{.chain = 0, .branch = 0}));
    EXPECT_EQ(definition(1).branch, std::nullopt);
}

TEST_F(ConditionToolCallsTest, BranchWithAChainAndAConditionPutsTheValueInAnElseifOfTheChain) {
    put_a_in_a_windows_block();

    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":1,"block":"branch",)"
                                    R"("chain":0,"condition":{"platform":{"platforms":["linux"]}}})"),
              "OK");

    EXPECT_EQ(app().chains, (std::vector<ChainConditions>{{windows(), linux_platform()}}));
    EXPECT_EQ(definition(1).branch, (model::ChainBranch{.chain = 0, .branch = 1}));
}

TEST_F(ConditionToolCallsTest, BranchWithoutConditionPutsTheValueInTheElseOfTheChain) {
    put_a_in_a_windows_block();

    EXPECT_EQ(call("set_condition",
                   R"({"target":"app","category":"compile_definitions","index":2,"block":"branch","chain":0})"),
              "OK");

    EXPECT_EQ(app().chains, (std::vector<ChainConditions>{{windows(), std::nullopt}}));
    EXPECT_EQ(definition(2).branch, (model::ChainBranch{.chain = 0, .branch = 1}));
}

TEST_F(ConditionToolCallsTest, NoneMakesTheValueUnconditional) {
    put_a_in_a_windows_block();

    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":0,"block":"none"})"),
              "OK");

    EXPECT_EQ(definition(0).branch, std::nullopt);
    EXPECT_EQ(definition(0).configuration, std::nullopt);
}

TEST_F(ConditionToolCallsTest, AConfigurationGivesTheValueThisConfigurationTermAndNoneWithoutIt) {
    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":0,"block":"new",)"
                                    R"("condition":{"platform":{"platforms":["windows"]}},)"
                                    R"("configuration":{"configurations":["debug"],"negated":true}})"),
              "OK");
    EXPECT_EQ(definition(0).configuration,
              (ConfigurationTerm{.configurations = {Configuration::Debug}, .negated = true}));
    EXPECT_EQ(definition(0).branch, (model::ChainBranch{.chain = 0, .branch = 0}));

    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":0,"block":"none"})"),
              "OK");
    EXPECT_EQ(definition(0).configuration, std::nullopt);
}

TEST_F(ConditionToolCallsTest, NoneWithAConfigurationGivesTheUnconditionalValueThisConfigurationTerm) {
    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":1,"block":"none",)"
                                    R"("configuration":{"configurations":["release"]}})"),
              "OK");

    EXPECT_EQ(definition(1).branch, std::nullopt);
    EXPECT_EQ(definition(1).configuration, (ConfigurationTerm{.configurations = {Configuration::Release}}));
}

TEST_F(ConditionToolCallsTest, NewBlockWithoutConditionIsRefusedWithMissingArgumentCondition) {
    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":0,"block":"new"})"),
              std::unexpected(std::string{"Missing argument condition"}));
    EXPECT_TRUE(app().chains.empty());
}

TEST_F(ConditionToolCallsTest, BranchWithoutChainIsRefusedWithMissingArgumentChain) {
    put_a_in_a_windows_block();

    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":1,"block":"branch",)"
                                    R"("condition":{"platform":{"platforms":["linux"]}}})"),
              std::unexpected(std::string{"Missing argument chain"}));
    EXPECT_EQ(definition(1).branch, std::nullopt);
}

TEST_F(ConditionToolCallsTest, SetDirectoryConditionWithAConditionPutsTheAddSubdirectoryCallUnderIt) {
    EXPECT_EQ(call("set_directory_condition", TestsUnderEnableTests),
              "OK");

    EXPECT_EQ(tests_condition(), option("ENABLE_TESTS"));
}

TEST_F(ConditionToolCallsTest, SetDirectoryConditionWithoutConditionMakesTheCallUnconditional) {
    ASSERT_EQ(call("set_directory_condition", TestsUnderEnableTests),
              "OK");

    EXPECT_EQ(call("set_directory_condition", R"({"directory":"tests"})"), "OK");

    EXPECT_EQ(tests_condition(), std::nullopt);
}

TEST_F(ConditionToolCallsTest, AConditionOnAnUndeclaredOptionGivesTheRefusalOfProjectToolsAndChangesNothing) {
    const auto before = tools.project().value().project;

    const auto result = call("set_condition", R"({"target":"app","category":"compile_definitions","index":0,)"
                                              R"("block":"new","condition":{"option":{"name":"UNKNOWN"}}})");

    const auto expected = tools.set_condition("app", model::SettingCategory::CompileDefinitions, 0,
                                              {.block = tool::NewBlock{option("UNKNOWN")}});
    ASSERT_FALSE(expected.has_value());
    EXPECT_EQ(result, std::unexpected(expected.error()));
    EXPECT_EQ(tools.project().value().project, before);
}

TEST_F(ConditionToolCallsTest, ADirectoryConditionOnAnUndeclaredOptionGivesTheRefusalOfProjectTools) {
    const auto result =
        call("set_directory_condition", R"({"directory":"tests","condition":{"option":{"name":"UNKNOWN"}}})");

    const auto expected = tools.set_directory_condition("tests", option("UNKNOWN"));
    ASSERT_FALSE(expected.has_value());
    EXPECT_EQ(result, std::unexpected(expected.error()));
    EXPECT_EQ(tests_condition(), std::nullopt);
}

// A1: a value put in a new if(WIN32) block, then made unconditional again.
TEST_F(ConditionToolCallsTest, AValueIsPutInAWindowsBlockThenMadeUnconditionalAgain) {
    put_a_in_a_windows_block();
    EXPECT_EQ(definition(0).branch, (model::ChainBranch{.chain = 0, .branch = 0}));

    EXPECT_EQ(call("set_condition", R"({"target":"app","category":"compile_definitions","index":0,"block":"none"})"),
              "OK");
    EXPECT_EQ(definition(0).branch, std::nullopt);
}
