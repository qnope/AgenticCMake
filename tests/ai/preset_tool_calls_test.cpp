#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <expected>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

#include "ai/ai_tool.h"
#include "ai/preset_tool_calls.h"
#include "model/project.h"
#include "tool/project_tools.h"

using namespace agentic_cmake;
using ai::AiTool;
using ai::ToolResult;
using nlohmann::json;

namespace {

const std::string PresetsText = R"({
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

const std::filesystem::path PresetsPath = "/demo/CMakePresets.json";

// The presets files in memory, by path; a path that is not there has no file.
struct MemoryPresets {
    std::map<std::filesystem::path, tool::PresetsText> texts{{PresetsPath, PresetsText}};

    tool::PresetsStorageFactory factory() {
        return [this](const std::filesystem::path& file) {
            return tool::PresetsStorage{
                .read = [this, file]() -> std::expected<tool::PresetsText, std::string> {
                    const auto found = texts.find(file);
                    return found == texts.end() ? tool::PresetsText{} : found->second;
                },
                .write = [this, file](const tool::PresetsText& text) -> std::expected<void, std::string> {
                    texts[file] = text;
                    return {};
                }};
        };
    }
};

// A loaded project in /demo whose CMakePresets.json is in memory.
struct PresetToolCallsTest : ::testing::Test {
    MemoryPresets files;
    tool::ProjectTools tools{tool::ProjectToolsCallbacks{.reconfigure = [](const auto&) -> std::expected<void, std::string> { return {}; },
                                                         .presets_changed = [] {},
                                                         .error = [](const std::string&) {}},
                             files.factory()};

    PresetToolCallsTest() {
        tools.loaded({.kind = tool::LoadKind::Open, .project = model::Project{}, .source_folder = "/demo"});
    }

    ToolResult call(std::string_view name, const json& arguments) {
        const auto all = ai::preset_ai_tools();
        const auto found = std::ranges::find(all, name, [](const AiTool& tool) { return tool.definition.name; });
        if (found == all.end()) {
            return std::unexpected("No tool " + std::string{name});
        }
        return ai::call_tool(*found, tools, arguments.dump());
    }

    [[nodiscard]] json presets() const { return json::parse(files.texts.at(PresetsPath).value()); }

    // The configure preset `name`, or null when there is none.
    [[nodiscard]] json configure_preset(std::string_view name) const {
        for (const auto& preset : presets().value("configurePresets", json::array())) {
            if (preset.at("name").get<std::string>() == name) {
                return preset;
            }
        }
        return nullptr;
    }

    [[nodiscard]] json cache_variables(std::string_view preset) const {
        return configure_preset(preset).value("cacheVariables", json::object());
    }
};

}  // namespace

TEST_F(PresetToolCallsTest, AddPresetAddsThePreset) {
    EXPECT_EQ(call("add_preset", {{"kind", "configure"}, {"name", "ci"}}), "OK");

    EXPECT_FALSE(configure_preset("ci").is_null());
}

TEST_F(PresetToolCallsTest, RenamePresetGivesThePresetItsNewName) {
    EXPECT_EQ(call("rename_preset", {{"kind", "configure"}, {"old_name", "debug"}, {"new_name", "dev"}}), "OK");

    EXPECT_TRUE(configure_preset("debug").is_null());
    EXPECT_FALSE(configure_preset("dev").is_null());
}

TEST_F(PresetToolCallsTest, RemovePresetRemovesThePreset) {
    ASSERT_EQ(call("add_preset", {{"kind", "configure"}, {"name", "ci"}}), "OK");

    EXPECT_EQ(call("remove_preset", {{"kind", "configure"}, {"name", "ci"}}), "OK");

    EXPECT_TRUE(configure_preset("ci").is_null());
}

TEST_F(PresetToolCallsTest, SetPresetFieldWithAValueSetsTheField) {
    ASSERT_EQ(call("add_preset", {{"kind", "configure"}, {"name", "ci"}}), "OK");

    EXPECT_EQ(call("set_preset_field",
                   {{"kind", "configure"}, {"preset", "ci"}, {"path", {"binaryDir"}}, {"value", "build/ci"}}),
              "OK");

    EXPECT_EQ(configure_preset("ci").at("binaryDir"), "build/ci");
}

TEST_F(PresetToolCallsTest, SetPresetFieldTakesAnyJsonValue) {
    EXPECT_EQ(call("set_preset_field",
                   {{"kind", "configure"}, {"preset", "debug"}, {"path", {"environment"}}, {"value", {{"CC", "clang"}}}}),
              "OK");

    EXPECT_EQ(configure_preset("debug").at("environment"), (json{{"CC", "clang"}}));
}

TEST_F(PresetToolCallsTest, SetPresetFieldWithoutAValueRemovesTheField) {
    EXPECT_EQ(call("set_preset_field",
                   {{"kind", "configure"}, {"preset", "debug"}, {"path", json::array({"cacheVariables", "CMAKE_BUILD_TYPE"})}}),
              "OK");

    EXPECT_EQ(configure_preset("debug"), (json{{"name", "debug"}}));
}

TEST_F(PresetToolCallsTest, SetPresetCacheVariableWithADifferentOldNameRenamesIt) {
    EXPECT_EQ(call("set_preset_cache_variable", {{"preset", "debug"},
                                                 {"name", "MY_TYPE"},
                                                 {"value", "Release"},
                                                 {"type", "STRING"},
                                                 {"old_name", "CMAKE_BUILD_TYPE"}}),
              "OK");

    EXPECT_EQ(cache_variables("debug"), (json{{"MY_TYPE", {{"type", "STRING"}, {"value", "Release"}}}}));
}

TEST_F(PresetToolCallsTest, SetPresetCacheVariableWithoutTypeAndOldNameAddsIt) {
    EXPECT_EQ(call("set_preset_cache_variable", {{"preset", "debug"}, {"name", "OPT"}, {"value", "ON"}}), "OK");

    EXPECT_EQ(cache_variables("debug"), (json{{"CMAKE_BUILD_TYPE", "Debug"}, {"OPT", "ON"}}));
}

TEST_F(PresetToolCallsTest, RemovePresetCacheVariableRemovesIt) {
    EXPECT_EQ(call("remove_preset_cache_variable", {{"preset", "debug"}, {"name", "CMAKE_BUILD_TYPE"}}), "OK");

    EXPECT_FALSE(cache_variables("debug").contains("CMAKE_BUILD_TYPE"));
}

TEST_F(PresetToolCallsTest, RemovePresetCacheVariableOfAnUnknownPresetGivesTheRefusalOfProjectTools) {
    const auto refusal = tools.remove_preset_cache_variable("nope", "CMAKE_BUILD_TYPE");
    ASSERT_FALSE(refusal);

    EXPECT_EQ(call("remove_preset_cache_variable", {{"preset", "nope"}, {"name", "CMAKE_BUILD_TYPE"}}),
              std::unexpected(refusal.error()));
    EXPECT_EQ(files.texts.at(PresetsPath), PresetsText);
}
