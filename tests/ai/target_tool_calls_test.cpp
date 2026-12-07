#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "../tool/project_tools_test_helpers.h"
#include "ai/ai_tool.h"
#include "ai/target_tool_calls.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "model/target_settings.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using namespace agentic_cmake::model;
using ai::ToolResult;
using nlohmann::json;
using tool::project_tools_test::Calls;
using tool::project_tools_test::MemoryPresets;

namespace {

SettingValue value(std::string text, Visibility visibility = Visibility::Private) {
    return {.value = std::move(text), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 5}};
}

// The project `Demo`: the executable `app` in the top-level directory, with the sources main.cpp and extra.cpp and
// the definition ONE, and the static library `core` in the directory `lib`.
Project demo_project() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .directory = 0,
               .definition_file = "CMakeLists.txt",
               .definition_line = 4,
               .editable = true};
    app.declared.sources = {value("main.cpp"), value("extra.cpp")};
    app.declared.compile_definitions = {value("ONE")};
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .directory = 1,
                .definition_file = "lib/CMakeLists.txt",
                .definition_line = 1,
                .editable = true};
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                    Directory{.source_path = "lib", .parent = 0, .targets = {"core"}}},
                   {app, core}, {}, "Demo"};
}

const json LinkFmt = {{"target", "app"},
                      {"port", "fmt"},
                      {"find_package_name", "fmt"},
                      {"imported_target", "fmt::fmt"},
                      {"visibility", "private"}};

// A valid call of each of the 16 target tools on demo_project().
const std::vector<std::pair<std::string, json>>& every_target_tool_call() {
    static const std::vector<std::pair<std::string, json>> calls{
        {"create_target", {{"name", "util"}, {"type", "static_library"}, {"directory", "lib"}}},
        {"delete_target", {{"target", "app"}}},
        {"rename_target", {{"target", "app"}, {"new_name", "main"}}},
        {"change_target_type", {{"target", "core"}, {"type", "shared_library"}}},
        {"add_value", {{"target", "app"}, {"category", "compile_definitions"}, {"value", "TWO"}}},
        {"remove_value", {{"target", "app"}, {"category", "sources"}, {"index", 0}}},
        {"remove_values", {{"target", "app"}, {"values", {{{"category", "sources"}, {"index", 0}}}}}},
        {"change_value", {{"target", "app"}, {"category", "sources"}, {"index", 0}, {"value", "first.cpp"}}},
        {"change_visibility",
         {{"target", "app"}, {"category", "sources"}, {"index", 0}, {"visibility", "public"}}},
        {"add_source", {{"target", "app"}, {"path", "util.cpp"}}},
        {"set_precompile_headers_reuse", {{"target", "app"}, {"from", "core"}}},
        {"link_package", LinkFmt},
        {"add_namespace", {{"namespace", "Demo"}}},
        {"link_qt_modules", {{"target", "app"}, {"modules", {"Core", "Widgets"}}, {"visibility", "private"}}},
        {"set_target_auto", {{"target", "app"}, {"switch", "automoc"}, {"on", true}}},
        {"set_project_auto", {{"switch", "autouic"}, {"on", true}}},
    };
    return calls;
}

struct TargetToolCallsTest : ::testing::Test {
    MemoryPresets files;
    Calls calls;
    tool::ProjectTools tools{calls.callbacks(), files.factory()};

    void load(bool read_only = false) {
        tools.loaded({.project = demo_project(), .source_folder = "/demo", .read_only = read_only});
    }

    // Calls the target tool `name` with `arguments`, as the model writes them.
    ToolResult call(std::string_view name, const json& arguments) {
        static const auto all = ai::target_ai_tools();
        const auto found = std::ranges::find(all, name, [](const ai::AiTool& tool) { return tool.definition.name; });
        if (found == all.end()) {
            return std::unexpected("No tool " + std::string{name});
        }
        return ai::call_tool(*found, tools, arguments.dump());
    }

    [[nodiscard]] PendingProject pending() const { return tools.project().value(); }
    [[nodiscard]] Target target(std::string_view name) const { return tools.target(name).value(); }
};

const ToolResult Ok{"OK"};

TEST_F(TargetToolCallsTest, CreateTargetPutsTheNewTargetInTheDirectoryOfThePath) {
    load();
    ASSERT_EQ(call("create_target", {{"name", "util"}, {"type", "static_library"}, {"directory", "lib"}}), Ok);
    EXPECT_EQ(target("util").type, TargetType::StaticLibrary);
    EXPECT_EQ(target("util").directory, 1U);
}

TEST_F(TargetToolCallsTest, CreateTargetWithASubdirectoryPutsTheTargetInTheNewSubdirectory) {
    load();
    ASSERT_EQ(call("create_target",
                   {{"name", "ui"}, {"type", "shared_library"}, {"directory", "lib"}, {"subdirectory", "ui"}}),
              Ok);
    EXPECT_EQ(pending().project.directories().at(target("ui").directory).source_path, "lib/ui");
}

TEST_F(TargetToolCallsTest, CreateTargetInAnUnknownDirectoryIsRefused) {
    load();
    const auto before = pending();

    ASSERT_EQ(call("create_target", {{"name", "util"}, {"type", "static_library"}, {"directory", "nowhere"}}),
              std::unexpected<std::string>("Unknown directory nowhere"));
    EXPECT_EQ(pending(), before);
}

TEST_F(TargetToolCallsTest, DeleteTargetRemovesTheTarget) {
    load();
    ASSERT_EQ(call("delete_target", {{"target", "app"}}), Ok);
    EXPECT_FALSE(pending().project.find_target("app").has_value());
}

TEST_F(TargetToolCallsTest, RenameTargetGivesTheTargetItsNewName) {
    load();
    ASSERT_EQ(call("rename_target", {{"target", "app"}, {"new_name", "main"}}), Ok);
    EXPECT_FALSE(pending().project.find_target("app").has_value());
    EXPECT_EQ(target("main").type, TargetType::Executable);
}

TEST_F(TargetToolCallsTest, ChangeTargetTypeGivesTheTargetItsNewType) {
    load();
    ASSERT_EQ(call("change_target_type", {{"target", "core"}, {"type", "shared_library"}}), Ok);
    EXPECT_EQ(target("core").type, TargetType::SharedLibrary);
}

TEST_F(TargetToolCallsTest, AddValuePutsTheValueAtTheEndOfTheCategory) {
    load();
    ASSERT_EQ(call("add_value",
                   {{"target", "app"},
                    {"category", "compile_definitions"},
                    {"value", "TWO"},
                    {"visibility", "public"}}),
              Ok);
    EXPECT_EQ(target("app").declared.compile_definitions.back(), value("TWO", Visibility::Public));
}

TEST_F(TargetToolCallsTest, AddValueWithoutVisibilityGivesTheVisibilityNone) {
    load();
    ASSERT_EQ(call("add_value", {{"target", "app"}, {"category", "compile_options"}, {"value", "-Wall"}}), Ok);
    EXPECT_EQ(target("app").declared.compile_options, (std::vector{value("-Wall", Visibility::None)}));
}

TEST_F(TargetToolCallsTest, RemoveValueRemovesTheValueAtTheIndex) {
    load();
    ASSERT_EQ(call("remove_value", {{"target", "app"}, {"category", "sources"}, {"index", 0}}), Ok);
    EXPECT_EQ(target("app").declared.sources, (std::vector{value("extra.cpp")}));
}

TEST_F(TargetToolCallsTest, RemoveValuesRemovesEveryValueAndOneUndoBringsThemBack) {
    load();
    const auto before = target("app").declared;
    const json values = {{{"category", "sources"}, {"index", 1}}, {{"category", "compile_definitions"}, {"index", 0}}};

    ASSERT_EQ(call("remove_values", {{"target", "app"}, {"values", values}}), Ok);
    EXPECT_EQ(target("app").declared.sources, (std::vector{value("main.cpp")}));
    EXPECT_TRUE(target("app").declared.compile_definitions.empty());

    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(target("app").declared, before);
}

TEST_F(TargetToolCallsTest, ChangeValueGivesTheValueAtTheIndexItsNewText) {
    load();
    ASSERT_EQ(call("change_value", {{"target", "app"}, {"category", "sources"}, {"index", 1}, {"value", "other.cpp"}}),
              Ok);
    EXPECT_EQ(target("app").declared.sources.at(1).value, "other.cpp");
}

TEST_F(TargetToolCallsTest, ChangeVisibilityGivesTheValueAtTheIndexItsNewVisibility) {
    load();
    ASSERT_EQ(call("change_visibility",
                   {{"target", "app"}, {"category", "sources"}, {"index", 1}, {"visibility", "public"}}),
              Ok);
    EXPECT_EQ(target("app").declared.sources.at(1).visibility, Visibility::Public);
}

TEST_F(TargetToolCallsTest, AddSourceAddsTheSourceThatUndoRemovesAndAnUnknownTargetIsRefused) {
    load();
    const auto before = pending();

    ASSERT_EQ(call("add_source", {{"target", "app"}, {"path", "util.cpp"}}), Ok);
    EXPECT_EQ(target("app").declared.sources.back().value, "util.cpp");

    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(pending(), before);
    ASSERT_EQ(call("add_source", {{"target", "nope"}, {"path", "util.cpp"}}),
              std::unexpected(tools.add_source("nope", "util.cpp").error()));
    EXPECT_EQ(pending(), before);
}

TEST_F(TargetToolCallsTest, LinkPackageLinksTheImportedTargetAndAddsThePackage) {
    load();
    ASSERT_EQ(call("link_package", LinkFmt), Ok);
    EXPECT_EQ(target("app").declared.links.back().value, "fmt::fmt");
    EXPECT_EQ(pending().packages,
              (std::vector{LinkedPackage{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"}}));
}

TEST_F(TargetToolCallsTest, AddNamespaceGivesEveryLibraryItsAliasInTheNamespace) {
    load();
    ASSERT_EQ(call("add_namespace", {{"namespace", "Demo"}}), Ok);
    EXPECT_EQ(pending().project.aliases().at("Demo::core"), "core");
}

TEST_F(TargetToolCallsTest, LinkQtModulesWithoutAddToVcpkgLinksEachModuleAndAddsNoPort) {
    load();
    ASSERT_EQ(call("link_qt_modules", {{"target", "app"}, {"modules", {"Core", "Widgets"}}, {"visibility", "public"}}),
              Ok);
    EXPECT_EQ(target("app").declared.links,
              (std::vector{value("Qt6::Core", Visibility::Public), value("Qt6::Widgets", Visibility::Public)}));
    EXPECT_EQ(pending().qt_modules,
              (std::vector{LinkedQtModule{.module = "Core"}, LinkedQtModule{.module = "Widgets"}}));
}

TEST_F(TargetToolCallsTest, LinkQtModulesWithAddToVcpkgAddsThePort) {
    load();
    ASSERT_EQ(call("link_qt_modules",
                   {{"target", "app"}, {"modules", {"Core"}}, {"visibility", "private"}, {"add_to_vcpkg", true}}),
              Ok);
    EXPECT_EQ(pending().qt_modules, (std::vector{LinkedQtModule{.module = "Core", .add_to_vcpkg = true}}));
}

TEST_F(TargetToolCallsTest, SetTargetAutoTurnsTheSwitchOfTheTarget) {
    load();
    ASSERT_EQ(call("set_target_auto", {{"target", "app"}, {"switch", "autorcc"}, {"on", true}}), Ok);
    EXPECT_TRUE(target("app").qt_auto.rcc.on);
    EXPECT_FALSE(target("app").qt_auto.moc.on);
}

TEST_F(TargetToolCallsTest, SetProjectAutoTurnsTheSwitchOfTheProject) {
    load();
    ASSERT_EQ(call("set_project_auto", {{"switch", "autouic"}, {"on", true}}), Ok);
    EXPECT_TRUE(pending().project.qt_auto().uic.on);
    EXPECT_FALSE(pending().project.qt_auto().moc.on);
}

TEST_F(TargetToolCallsTest, EveryTargetToolOnAReadOnlyProjectGivesTheRefusalOfProjectToolsAndChangesNothing) {
    load(true);
    const auto before = pending();

    for (const auto& [name, arguments] : every_target_tool_call()) {
        EXPECT_EQ(call(name, arguments), std::unexpected<std::string>("The project is read-only.")) << name;
    }
    EXPECT_EQ(pending(), before);
}

TEST_F(TargetToolCallsTest, EveryTargetToolWithNoProjectGivesTheRefusalOfProjectTools) {
    const auto before = tools.state();

    for (const auto& [name, arguments] : every_target_tool_call()) {
        EXPECT_EQ(call(name, arguments), std::unexpected<std::string>("No project is loaded.")) << name;
    }
    EXPECT_EQ(tools.state(), before);
}

TEST_F(TargetToolCallsTest, ATargetToolOnAnUnknownTargetGivesTheRefusalOfProjectToolsAndChangesNothing) {
    load();
    const auto before = pending();

    ASSERT_EQ(call("delete_target", {{"target", "nope"}}), std::unexpected<std::string>("Unknown target nope"));
    ASSERT_EQ(call("set_target_auto", {{"target", "nope"}, {"switch", "automoc"}, {"on", true}}),
              std::unexpected<std::string>("Unknown target nope"));
    EXPECT_EQ(pending(), before);
}

}  // namespace
