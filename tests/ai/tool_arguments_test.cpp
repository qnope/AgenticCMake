#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <string>
#include <utility>
#include <vector>

#include "ai/ai_tool.h"
#include "ai/tool_arguments.h"
#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_auto.h"
#include "model/target_settings.h"
#include "presets/presets_file.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using ai::AiTool;
using ai::BlockKind;
using ai::ToolResult;
using nlohmann::json;

namespace {

// A tool whose schema requires a string `target` and an enumeration `visibility`, and that answers `done`.
AiTool visibility_tool() {
    return AiTool{
        .definition = {.name = "set_visibility",
                       .description = "Sets a visibility",
                       .parameters = {{"type", "object"},
                                      {"properties",
                                       {{"target", {{"type", "string"}}},
                                        {"visibility", ai::enum_schema<model::Visibility>()},
                                        {"index", {{"type", "integer"}}}}},
                                      {"required", {"target", "visibility"}}}},
        .call = [](tool::ProjectTools&, const json&) -> ToolResult { return "done"; },
    };
}

ToolResult call(const AiTool& tool, const std::string& arguments) {
    tool::ProjectTools tools{tool::ProjectToolsCallbacks{}};
    return ai::call_tool(tool, tools, arguments);
}

}  // namespace

TEST(ToolArgumentsTest, ArgumentsThatAreNotAJsonObjectAreRefused) {
    EXPECT_EQ(call(visibility_tool(), "[1,2]"), std::unexpected("The arguments are not a JSON object"));
    EXPECT_EQ(call(visibility_tool(), "not json"), std::unexpected("The arguments are not a JSON object"));
}

TEST(ToolArgumentsTest, AToolChecksItsRequiredArgumentsThenTheirEnumerations) {
    EXPECT_EQ(call(visibility_tool(), R"({"visibility":"protected"})"),
              std::unexpected("Missing argument target"));
    EXPECT_EQ(call(visibility_tool(), R"({"target":"app","visibility":"protected"})"),
              std::unexpected("Argument visibility must be one of: none, public, private, interface"));
}

TEST(ToolArgumentsTest, AToolChecksTheTypesOfItsArguments) {
    EXPECT_EQ(call(visibility_tool(), R"({"target":"app","visibility":"public","index":"one"})"),
              std::unexpected("Argument index must be an integer"));
}

TEST(ToolArgumentsTest, AToolWithValidArgumentsGivesTheResultOfItsCall) {
    EXPECT_EQ(call(visibility_tool(), R"({"target":"app","visibility":"public","index":2})"), "done");
}

TEST(ToolArgumentsTest, AMissingArgumentIsRefused) {
    EXPECT_EQ(ai::string_argument(json::object(), "target"), std::unexpected("Missing argument target"));
    EXPECT_EQ(ai::enum_argument<model::Visibility>(json::object(), "visibility"),
              std::unexpected("Missing argument visibility"));
}

TEST(ToolArgumentsTest, AStringArgumentOfAnotherTypeIsRefused) {
    EXPECT_EQ(ai::string_argument(json{{"target", 3}}, "target"),
              std::unexpected("Argument target must be a string"));
    EXPECT_EQ(ai::string_argument(json{{"target", "app"}}, "target"), "app");
}

TEST(ToolArgumentsTest, AnIntegerArgumentOfAnotherTypeIsRefused) {
    EXPECT_EQ(ai::integer_argument(json{{"index", "1"}}, "index"),
              std::unexpected("Argument index must be an integer"));
    EXPECT_EQ(ai::integer_argument(json{{"index", 1.5}}, "index"),
              std::unexpected("Argument index must be an integer"));
    EXPECT_EQ(ai::integer_argument(json{{"index", 4}}, "index"), 4);
}

TEST(ToolArgumentsTest, ABooleanArgumentOfAnotherTypeIsRefused) {
    EXPECT_EQ(ai::boolean_argument(json{{"on", 1}}, "on"), std::unexpected("Argument on must be a boolean"));
    EXPECT_EQ(ai::boolean_argument(json{{"on", true}}, "on"), true);
}

TEST(ToolArgumentsTest, AnArrayOfStringsArgumentOfAnotherTypeIsRefused) {
    EXPECT_EQ(ai::strings_argument(json{{"modules", "Core"}}, "modules"),
              std::unexpected("Argument modules must be an array of strings"));
    EXPECT_EQ(ai::strings_argument(json{{"modules", {"Core", 1}}}, "modules"),
              std::unexpected("Argument modules must be an array of strings"));
    EXPECT_EQ(ai::strings_argument(json{{"modules", {"Core", "Gui"}}}, "modules"),
              (std::vector<std::string>{"Core", "Gui"}));
}

TEST(ToolArgumentsTest, AnArrayOfObjectsArgumentOfAnotherTypeIsRefused) {
    EXPECT_EQ(ai::objects_argument(json{{"entries", json::object()}}, "entries"),
              std::unexpected("Argument entries must be an array of objects"));
    EXPECT_EQ(ai::objects_argument(json{{"entries", {json::object(), "x"}}}, "entries"),
              std::unexpected("Argument entries must be an array of objects"));
    EXPECT_EQ(ai::objects_argument(json{{"entries", {{{"name", "a"}}}}}, "entries"),
              (std::vector<json>{{{"name", "a"}}}));
}

TEST(ToolArgumentsTest, AnOptionalArgumentMayBeAbsentButNotOfAnotherType) {
    EXPECT_EQ(ai::optional_string_argument(json::object(), "folder"), ai::Argument<std::optional<std::string>>{});
    EXPECT_EQ(ai::optional_string_argument(json{{"folder", 1}}, "folder"),
              std::unexpected("Argument folder must be a string"));
    EXPECT_EQ(ai::optional_enum_argument<BlockKind>(json::object(), "block"), ai::Argument<std::optional<BlockKind>>{});
    EXPECT_EQ(ai::optional_enum_argument<BlockKind>(json{{"block", "new"}}, "block"),
              ai::Argument<std::optional<BlockKind>>{BlockKind::New});
}

namespace {

// Checks that each text of `values` gives its enumerator, and that an unknown text is refused with every text.
template <class Enum>
void expect_enumeration(const std::vector<std::pair<std::string, Enum>>& values, const std::string& texts) {
    for (const auto& [text, value] : values) {
        EXPECT_EQ(ai::enum_argument<Enum>(json{{"kind", text}}, "kind"), value) << text;
    }
    EXPECT_EQ(ai::enum_argument<Enum>(json{{"kind", "unknown"}}, "kind"),
              std::unexpected("Argument kind must be one of: " + texts));
    EXPECT_EQ(ai::enum_argument<Enum>(json{{"kind", 1}}, "kind"), std::unexpected("Argument kind must be a string"));
}

}  // namespace

TEST(ToolArgumentsTest, Visibility) {
    using enum model::Visibility;
    expect_enumeration<model::Visibility>(
        {{"none", None}, {"public", Public}, {"private", Private}, {"interface", Interface}},
        "none, public, private, interface");
}

TEST(ToolArgumentsTest, SettingCategory) {
    using enum model::SettingCategory;
    expect_enumeration<model::SettingCategory>(
        {{"sources", Sources},
         {"include_directories", IncludeDirectories},
         {"compile_definitions", CompileDefinitions},
         {"compile_options", CompileOptions},
         {"compile_features", CompileFeatures},
         {"links", Links},
         {"aliases", Aliases},
         {"precompile_headers", PrecompileHeaders}},
        "sources, include_directories, compile_definitions, compile_options, compile_features, links, aliases, "
        "precompile_headers");
}

TEST(ToolArgumentsTest, TargetType) {
    using enum model::TargetType;
    expect_enumeration<model::TargetType>(
        {{"executable", Executable},
         {"static_library", StaticLibrary},
         {"shared_library", SharedLibrary},
         {"module_library", ModuleLibrary},
         {"object_library", ObjectLibrary},
         {"interface_library", InterfaceLibrary},
         {"utility", Utility}},
        "executable, static_library, shared_library, module_library, object_library, interface_library, utility");
}

TEST(ToolArgumentsTest, PresetKind) {
    using enum presets::PresetKind;
    expect_enumeration<presets::PresetKind>(
        {{"configure", Configure}, {"build", Build}, {"test", Test}, {"package", Package}, {"workflow", Workflow}},
        "configure, build, test, package, workflow");
}

TEST(ToolArgumentsTest, QtSwitch) {
    using enum model::QtAuto;
    expect_enumeration<model::QtAuto>({{"automoc", Moc}, {"autouic", Uic}, {"autorcc", Rcc}},
                                      "automoc, autouic, autorcc");
}

TEST(ToolArgumentsTest, Block) {
    using enum BlockKind;
    expect_enumeration<BlockKind>({{"none", None}, {"new", New}, {"branch", Branch}}, "none, new, branch");
}

TEST(ToolArgumentsTest, Compiler) {
    using enum cmake::Compiler;
    expect_enumeration<cmake::Compiler>(
        {{"msvc", Msvc}, {"gnu", Gnu}, {"clang", Clang}, {"apple_clang", AppleClang}, {"intel_llvm", IntelLlvm}},
        "msvc, gnu, clang, apple_clang, intel_llvm");
}

TEST(ToolArgumentsTest, Platform) {
    using enum cmake::Platform;
    expect_enumeration<cmake::Platform>({{"windows", Windows}, {"apple", Apple}, {"linux", Linux}},
                                        "windows, apple, linux");
}

TEST(ToolArgumentsTest, Configuration) {
    using enum cmake::Configuration;
    expect_enumeration<cmake::Configuration>(
        {{"debug", Debug}, {"release", Release}, {"rel_with_deb_info", RelWithDebInfo}, {"min_size_rel", MinSizeRel}},
        "debug, release, rel_with_deb_info, min_size_rel");
}
