#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/condition_tool_calls.h"
#include "ai/edit_tool_calls.h"
#include "ai/move_tool_calls.h"
#include "ai/option_tool_calls.h"
#include "ai/preset_tool_calls.h"
#include "ai/read_tool_calls.h"
#include "ai/target_tool_calls.h"
#include "ai/tool_catalog.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "presets/presets_file.h"
#include "read_tool_calls_fixture.h"
#include "tool/project_tools.h"
#include "tool/read_tools.h"

using namespace agentic_cmake;
using namespace agentic_cmake::read_tools_fixture;
using ai::ToolResult;

namespace {

// The catalog, built once for the whole suite: building the JSON schemas of its tools takes more time than a call.
const ai::ToolCatalog& catalog() {
    static const ai::ToolCatalog built;
    return built;
}

// The names of the tools of the seven groups, built once.
const std::set<std::string>& group_names() {
    static const auto built = [] {
        std::set<std::string> names;
        for (const auto& group : {ai::target_ai_tools(), ai::condition_ai_tools(), ai::option_ai_tools(),
                                  ai::move_ai_tools(), ai::edit_ai_tools(), ai::preset_ai_tools(),
                                  ai::read_ai_tools()}) {
            for (const auto& tool : group) {
                names.insert(tool.definition.name);
            }
        }
        return names;
    }();
    return built;
}

std::set<std::string> catalog_names() {
    std::set<std::string> names;
    for (const auto& definition : catalog().definitions()) {
        names.insert(definition.name);
    }
    return names;
}

// The tools of the catalog, called by name on the loaded project demo_project().
class ToolCatalogTest : public ::testing::Test {
protected:
    static void SetUpTestSuite() {
        catalog();
        group_names();
    }

    ToolCatalogTest() {
        tools.loaded({.project = demo_project(), .source_folder = "/demo", .cache_entries = cache_entries()});
    }

    ToolResult call(std::string_view name, std::string_view arguments) {
        return catalog().call(name, tools, arguments);
    }

    [[nodiscard]] model::PendingProject pending() const { return tools.project().value(); }

    [[nodiscard]] model::Target target(std::string_view name) const {
        const auto project = pending().project;
        return *std::ranges::find(project.targets(), name, &model::Target::name);
    }

    [[nodiscard]] std::string folder_of(std::string_view name) const {
        return pending().project.directories().at(target(name).directory).source_path;
    }

    tool::ProjectTools tools{tool::ProjectToolsCallbacks{}, memory_presets, demo_folders()};
};

}  // namespace

// B69, A1
TEST_F(ToolCatalogTest, TheCatalogHas43DefinitionsWithDifferentNamesDescriptionsAndSchemas) {
    const auto& definitions = catalog().definitions();

    ASSERT_EQ(definitions.size(), 43U);
    for (const auto& definition : definitions) {
        EXPECT_FALSE(definition.description.empty()) << definition.name;
        EXPECT_EQ(definition.parameters.value("type", ""), "object") << definition.name;
        EXPECT_TRUE(definition.parameters.contains("properties")) << definition.name;
        EXPECT_TRUE(definition.parameters.contains("required")) << definition.name;
    }
    EXPECT_EQ(catalog_names().size(), 43U);
    EXPECT_FALSE(catalog_names().contains("new_project"));
}

// B69: the 43 tools are those of the seven groups.
TEST_F(ToolCatalogTest, TheCatalogHasTheToolsOfEveryGroup) {
    EXPECT_EQ(catalog_names(), group_names());
}

// B70, A1: a target tool.
TEST_F(ToolCatalogTest, AddSourceByNameAddsTheSource) {
    EXPECT_EQ(call("add_source", R"({"target":"app","path":"util.cpp"})"), "OK");

    EXPECT_EQ(target("app").declared.sources.back().value, "util.cpp");
}

// B70: a condition tool.
TEST_F(ToolCatalogTest, SetDirectoryConditionByNamePutsTheDirectoryUnderTheCondition) {
    EXPECT_EQ(call("set_directory_condition", R"({"directory":"libs","condition":{"option":{"name":"USE_APP"}}})"),
              "OK");

    EXPECT_EQ(pending().project.directories().at(1).condition, UseApp);
}

// B70: an option tool.
TEST_F(ToolCatalogTest, CreateOptionByNameDeclaresTheOption) {
    EXPECT_EQ(call("create_option", R"({"name":"USE_X","help":"Use X"})"), "OK");

    EXPECT_TRUE(pending().project.find_option("USE_X").has_value());
}

// B70: a move tool.
TEST_F(ToolCatalogTest, MoveTargetByNamePutsTheTargetInTheFolder) {
    EXPECT_EQ(call("move_target", R"({"target":"core","folder":"app"})"), "OK");

    EXPECT_EQ(folder_of("core"), "app");
}

// B70: an edit and variable tool.
TEST_F(ToolCatalogTest, SetVariableByNameMakesTheValuePending) {
    EXPECT_EQ(call("set_variable", R"({"name":"CMAKE_BUILD_TYPE","value":"Release"})"), "OK");

    const auto build_type = tools.variables().value().at(0);
    EXPECT_EQ(build_type.entry.value, "Release");
    EXPECT_TRUE(build_type.pending);
}

// B70: a preset tool, refused as the project tools refuse a preset that already exists.
TEST_F(ToolCatalogTest, AddPresetByNameOfAnExistingPresetGivesTheRefusalOfTheProjectTools) {
    const auto result = call("add_preset", R"({"kind":"configure","name":"debug"})");

    const auto expected = tools.add_preset(presets::PresetKind::Configure, "debug");
    ASSERT_FALSE(expected.has_value());
    EXPECT_EQ(result, std::unexpected(expected.error()));
}

// B12: the tool that sets or removes the reuse of precompiled headers.
TEST_F(ToolCatalogTest, TheCatalogListsSetPrecompileHeadersReuseWithItsTargetAndFrom) {
    const auto& definitions = catalog().definitions();
    const auto found = std::ranges::find(definitions, std::string{"set_precompile_headers_reuse"},
                                         &ai::ToolDefinition::name);

    ASSERT_NE(found, definitions.end());
    const auto& parameters = found->parameters;
    EXPECT_EQ(parameters["properties"]["target"].value("type", ""), "string");
    EXPECT_EQ(parameters["properties"]["from"].value("type", ""), "string");
    EXPECT_EQ(parameters["required"], nlohmann::json({"target", "from"}));
}

// B70: a read tool.
TEST_F(ToolCatalogTest, ReadTargetByNameGivesTheTarget) {
    const auto result = call("read_target", R"({"name":"core"})");

    ASSERT_TRUE(result.has_value()) << result.error_or("");
    EXPECT_NE(result->find(R"("name":"core")"), std::string::npos) << *result;
}

// B70: the arguments are checked against the schema of the tool.
TEST_F(ToolCatalogTest, AToolByNameWithAMissingArgumentIsRefused) {
    EXPECT_EQ(call("set_variable", R"({"value":"Release"})"), std::unexpected("Missing argument name"));
}

// B71, A1
TEST_F(ToolCatalogTest, AnUnknownNameIsRefusedAndChangesNothing) {
    const auto before = pending();

    EXPECT_EQ(call("run_shell", "{}"), std::unexpected("Unknown tool run_shell"));
    EXPECT_EQ(pending(), before);
}
