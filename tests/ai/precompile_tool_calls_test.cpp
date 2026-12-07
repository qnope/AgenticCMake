#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <filesystem>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/read_tool_calls.h"
#include "ai/target_tool_calls.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/target_settings.h"
#include "tool/project_tools.h"

// B12: the AI edits the precompiled headers through its tools.

using namespace agentic_cmake;
using namespace agentic_cmake::model;
using ai::ToolResult;
using nlohmann::json;

namespace {

Target target(std::string name, TargetType type, std::size_t directory, std::string file) {
    return {.name = std::move(name),
            .type = type,
            .directory = directory,
            .definition_file = std::move(file),
            .definition_line = 1,
            .editable = true};
}

// The executable `app` in the top-level directory and the static library `core` in the directory `lib`.
Project demo_project() {
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                    Directory{.source_path = "lib", .parent = 0, .targets = {"core"}}},
                   {target("app", TargetType::Executable, 0, "CMakeLists.txt"),
                    target("core", TargetType::StaticLibrary, 1, "lib/CMakeLists.txt")},
                   {},
                   "Demo"};
}

// No presets file: the tools never read nor write one.
tool::PresetsStorage no_presets(const std::filesystem::path&) {
    return {.read = []() -> std::expected<tool::PresetsText, std::string> { return tool::PresetsText{}; },
            .write = [](const tool::PresetsText&) -> std::expected<void, std::string> { return {}; }};
}

const json VectorInCore = {
    {"target", "core"}, {"category", "precompile_headers"}, {"value", "<vector>"}, {"visibility", "private"}};
const json AppFromCore = {{"target", "app"}, {"from", "core"}};

struct PrecompileToolCallsTest : ::testing::Test {
    tool::ProjectTools tools{tool::ProjectToolsCallbacks{}, no_presets};

    PrecompileToolCallsTest() { tools.loaded({.project = demo_project(), .source_folder = "/demo"}); }

    // Calls the target or read tool `name` with `arguments`, as the model writes them.
    ToolResult call(std::string_view name, const json& arguments) {
        static const auto all = [] {
            auto built = ai::target_ai_tools();
            std::ranges::move(ai::read_ai_tools(), std::back_inserter(built));
            return built;
        }();
        const auto found = std::ranges::find(all, name, [](const ai::AiTool& tool) { return tool.definition.name; });
        if (found == all.end()) {
            return std::unexpected("No tool " + std::string{name});
        }
        return ai::call_tool(*found, tools, arguments.dump());
    }

    [[nodiscard]] PendingProject pending() const { return tools.project().value(); }
    [[nodiscard]] TargetSettings declared(std::string_view name) const { return tools.target(name).value().declared; }
};

const ToolResult Ok{"OK"};

}  // namespace

TEST_F(PrecompileToolCallsTest, AddValueWithPrecompileHeadersAddsTheHeaderToTheTarget) {
    ASSERT_EQ(call("add_value", VectorInCore), Ok);

    ASSERT_EQ(declared("core").precompile_headers.size(), 1U);
    EXPECT_EQ(declared("core").precompile_headers[0].value, "<vector>");
    EXPECT_EQ(declared("core").precompile_headers[0].visibility, Visibility::Private);
}

// A1
TEST_F(PrecompileToolCallsTest, SetPrecompileHeadersReuseSetsTheReuseThatTheReadToolReports) {
    ASSERT_EQ(call("add_value", VectorInCore), Ok);

    ASSERT_EQ(call("set_precompile_headers_reuse", AppFromCore), Ok);

    ASSERT_EQ(declared("app").precompile_reuse.size(), 1U);
    EXPECT_EQ(declared("app").precompile_reuse[0].value, "core");
    EXPECT_EQ(declared("core").precompile_headers.size(), 1U);
    const auto app = call("read_target", {{"name", "app"}});
    ASSERT_TRUE(app.has_value()) << app.error_or("");
    EXPECT_TRUE(app->contains(R"("precompile_reuse":"core")")) << *app;
}

// A2
TEST_F(PrecompileToolCallsTest, SetPrecompileHeadersReuseWithAnEmptyFromRemovesTheReuse) {
    ASSERT_EQ(call("add_value", VectorInCore), Ok);
    ASSERT_EQ(call("set_precompile_headers_reuse", AppFromCore), Ok);

    ASSERT_EQ(call("set_precompile_headers_reuse", {{"target", "app"}, {"from", ""}}), Ok);

    EXPECT_TRUE(declared("app").precompile_reuse.empty());
    EXPECT_EQ(declared("core").precompile_headers.size(), 1U);
}

// A2
TEST_F(PrecompileToolCallsTest, ARefusedReuseGivesTheRefusalAsTheToolMessageAndChangesNothing) {
    ASSERT_EQ(call("add_value", VectorInCore), Ok);
    const auto before = pending();
    const auto undo_text = tools.state().undo_text;

    const auto refused = call("set_precompile_headers_reuse", {{"target", "app"}, {"from", "app"}});

    ASSERT_FALSE(refused.has_value());
    EXPECT_EQ(refused.error(), "app cannot reuse its own precompiled headers");
    EXPECT_EQ(call("set_precompile_headers_reuse", {{"target", "app"}, {"from", ""}}),
              std::unexpected<std::string>("app reuses no precompiled headers"));
    EXPECT_EQ(pending(), before);
    EXPECT_EQ(tools.state().undo_text, undo_text);
}
