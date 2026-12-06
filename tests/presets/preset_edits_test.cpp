#include "presets/preset_edits.h"

#include <gtest/gtest.h>

#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace presets = agentic_cmake::presets;

namespace {

using presets::FieldChange;
using presets::Json;
using presets::PresetKind;

const std::string Version2File = R"({
  "version": 2,
  "vendor": {"acme": {"x": 1}},
  "configurePresets": [
    {
      "name": "base",
      "hidden": true,
      "generator": "Ninja"
    },
    {
      "name": "debug",
      "inherits": "base",
      "binaryDir": "build/old",
      "unknownField": [1, 2],
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug",
        "B": "1"
      },
      "environment": {
        "CC": "gcc"
      }
    }
  ]
}
)";

FieldChange set_debug(std::vector<std::string> path, Json value) {
    return FieldChange{.kind = PresetKind::Configure, .preset = "debug", .path = std::move(path), .value = value};
}

FieldChange remove_debug(std::vector<std::string> path) {
    return FieldChange{.kind = PresetKind::Configure, .preset = "debug", .path = std::move(path), .value = {}};
}

Json debug_of(const std::string& text) {
    return Json::parse(text).at("configurePresets").at(1);
}

} // namespace

TEST(PresetEdits, SettingAFieldChangesOnlyItKeepingKeyOrderUnknownFieldsIndentAndFinalNewline) {
    const auto text = presets::apply_field_change(Version2File, set_debug({"binaryDir"}, "${sourceDir}/build/debug"));

    ASSERT_TRUE(text.has_value()) << text.error();
    const std::string expected = R"({
  "version": 2,
  "vendor": {
    "acme": {
      "x": 1
    }
  },
  "configurePresets": [
    {
      "name": "base",
      "hidden": true,
      "generator": "Ninja"
    },
    {
      "name": "debug",
      "inherits": "base",
      "binaryDir": "${sourceDir}/build/debug",
      "unknownField": [
        1,
        2
      ],
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug",
        "B": "1"
      },
      "environment": {
        "CC": "gcc"
      }
    }
  ]
}
)";
    EXPECT_EQ(*text, expected);
}

TEST(PresetEdits, SettingANewFieldAppendsIt) {
    const auto text = presets::apply_field_change(Version2File, set_debug({"generator"}, "Ninja"));

    ASSERT_TRUE(text.has_value()) << text.error();
    const Json debug = debug_of(*text);
    EXPECT_EQ(debug.at("generator"), "Ninja");
    EXPECT_EQ(std::prev(debug.end()).key(), "generator");
}

TEST(PresetEdits, RemovingAFieldRemovesOnlyIt) {
    const auto text = presets::apply_field_change(Version2File, remove_debug({"inherits"}));

    ASSERT_TRUE(text.has_value()) << text.error();
    Json expected = Json::parse(Version2File);
    expected["configurePresets"][1].erase("inherits");
    EXPECT_EQ(Json::parse(*text), expected);
}

TEST(PresetEdits, SettingACacheVariableEntryKeepsTheOtherEntries) {
    const auto changed = presets::apply_field_change(Version2File, set_debug({"cacheVariables", "B"}, "2"));
    const auto added = presets::apply_field_change(Version2File, set_debug({"cacheVariables", "C"}, "3"));

    ASSERT_TRUE(changed.has_value()) << changed.error();
    ASSERT_TRUE(added.has_value()) << added.error();
    EXPECT_EQ(debug_of(*changed).at("cacheVariables"), Json::parse(R"({"CMAKE_BUILD_TYPE": "Debug", "B": "2"})"));
    EXPECT_EQ(debug_of(*added).at("cacheVariables"),
              Json::parse(R"({"CMAKE_BUILD_TYPE": "Debug", "B": "1", "C": "3"})"));
}

TEST(PresetEdits, RemovingACacheVariableEntryKeepsTheOtherEntries) {
    const auto text = presets::apply_field_change(Version2File, remove_debug({"cacheVariables", "CMAKE_BUILD_TYPE"}));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(debug_of(*text).at("cacheVariables"), Json::parse(R"({"B": "1"})"));
}

TEST(PresetEdits, SettingAnEnvironmentEntryCreatesTheObjectWhenMissing) {
    FieldChange change{.kind = PresetKind::Configure, .preset = "base", .path = {"environment", "CXX"}, .value = "g++"};

    const auto text = presets::apply_field_change(Version2File, change);

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(Json::parse(*text).at("configurePresets").at(0).at("environment"), Json::parse(R"({"CXX": "g++"})"));
}

TEST(PresetEdits, RemovingTheLastEnvironmentEntryRemovesTheEmptyObject) {
    const auto text = presets::apply_field_change(Version2File, remove_debug({"environment", "CC"}));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_FALSE(debug_of(*text).contains("environment"));
}

TEST(PresetEdits, AChangeOfAnUnknownPresetIsRefusedWithAMessage) {
    FieldChange change{.kind = PresetKind::Build, .preset = "debug", .path = {"jobs"}, .value = 4};

    const auto text = presets::apply_field_change(Version2File, change);

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("debug"), std::string::npos);
}

TEST(PresetEdits, AChangeOfAnInvalidTextIsRefusedWithAMessage) {
    const auto text = presets::apply_field_change("{not json", set_debug({"binaryDir"}, "b"));

    ASSERT_FALSE(text.has_value());
    EXPECT_FALSE(text.error().empty());
}

TEST(PresetEdits, AFieldThatNeedsANewerVersionRaisesIt) {
    const auto text = presets::apply_field_change(Version2File, set_debug({"toolchainFile"}, "tc.cmake"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(Json::parse(*text).at("version"), 3);
}

TEST(PresetEdits, AFieldOfAnOldEnoughVersionKeepsTheVersion) {
    const auto text = presets::apply_field_change(Version2File, set_debug({"binaryDir"}, "b"));

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(Json::parse(*text).at("version"), 2);
}

TEST(PresetEdits, AHighEnoughVersionIsKept) {
    std::string text = Version2File;
    text.replace(text.find("\"version\": 2"), 12, "\"version\": 10");

    const auto changed = presets::apply_field_change(text, set_debug({"condition"}, nullptr));

    ASSERT_TRUE(changed.has_value()) << changed.error();
    EXPECT_EQ(Json::parse(*changed).at("version"), 10);
}

TEST(PresetEdits, AnEmptyTextGivesAVersion6FileWithTheNewPreset) {
    const auto text = presets::add_preset("", PresetKind::Configure, "dev");

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(*text, R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "dev",
      "binaryDir": "${sourceDir}/build/${presetName}"
    }
  ]
}
)");
}

TEST(PresetEdits, AWorkflowPresetWithoutAVisibleConfigurePresetIsRefusedWithAMessage) {
    const std::string only_hidden = R"({"version": 6, "configurePresets": [{"name": "base", "hidden": true}]})";

    const auto from_empty = presets::add_preset("", PresetKind::Workflow, "ci");
    const auto from_hidden = presets::add_preset(only_hidden, PresetKind::Workflow, "ci");

    ASSERT_FALSE(from_empty.has_value());
    ASSERT_FALSE(from_hidden.has_value());
    EXPECT_NE(from_empty.error().find("a workflow preset needs a configure preset first"), std::string::npos);
    EXPECT_EQ(from_hidden.error(), from_empty.error());
}

TEST(PresetEdits, ABuildTestOrPackagePresetWithoutAVisibleConfigurePresetIsRefusedWithAMessage) {
    const std::string only_hidden = R"({"version": 6, "configurePresets": [{"name": "base", "hidden": true}]})";
    const std::vector<std::pair<PresetKind, std::string>> kinds{
        {PresetKind::Build, "a build preset needs a configure preset first"},
        {PresetKind::Test, "a test preset needs a configure preset first"},
        {PresetKind::Package, "a package preset needs a configure preset first"},
    };
    for (const auto& [kind, message] : kinds) {
        const auto from_empty = presets::add_preset("", kind, "mine");
        const auto from_hidden = presets::add_preset(only_hidden, kind, "mine");

        ASSERT_FALSE(from_empty.has_value()) << *from_empty;
        ASSERT_FALSE(from_hidden.has_value()) << *from_hidden;
        EXPECT_NE(from_empty.error().find(message), std::string::npos) << from_empty.error();
        EXPECT_EQ(from_hidden.error(), from_empty.error());
    }
}

TEST(PresetEdits, ABlankTextGivesAVersion6FileWithTheNewPreset) {
    const auto text = presets::add_preset("  \n", PresetKind::Configure, "dev");

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(Json::parse(*text), Json::parse(R"({"version": 6, "configurePresets": [
        {"name": "dev", "binaryDir": "${sourceDir}/build/${presetName}"}]})"));
}

TEST(PresetEdits, ANewConfigurePresetGetsItsBinaryDirAndIsAppendedToItsKind) {
    const auto text = presets::add_preset(Version2File, PresetKind::Configure, "release");

    ASSERT_TRUE(text.has_value()) << text.error();
    const Json root = Json::parse(*text);
    EXPECT_EQ(root.at("configurePresets").size(), 3U);
    EXPECT_EQ(root.at("configurePresets").at(2),
              Json::parse(R"({"name": "release", "binaryDir": "${sourceDir}/build/${presetName}"})"));
}

TEST(PresetEdits, ANewConfigurePresetRaisesAVersionBelow3To3) {
    const std::string version5 = R"({"version": 5, "configurePresets": []})";

    const auto from_version2 = presets::add_preset(Version2File, PresetKind::Configure, "release");
    const auto from_version5 = presets::add_preset(version5, PresetKind::Configure, "release");

    ASSERT_TRUE(from_version2.has_value()) << from_version2.error();
    ASSERT_TRUE(from_version5.has_value()) << from_version5.error();
    EXPECT_EQ(Json::parse(*from_version2).at("version"), 3);
    EXPECT_EQ(Json::parse(*from_version5).at("version"), 5);
}

TEST(PresetEdits, ANewBuildTestOrPackagePresetGetsTheFirstVisibleConfigurePreset) {
    for (const PresetKind kind : {PresetKind::Build, PresetKind::Test, PresetKind::Package}) {
        const auto text = presets::add_preset(Version2File, kind, "mine");

        ASSERT_TRUE(text.has_value()) << text.error();
        const Json list = Json::parse(*text).at(std::string{presets::kind_key(kind)});
        EXPECT_EQ(list, Json::parse(R"([{"name": "mine", "configurePreset": "debug"}])"));
    }
}

TEST(PresetEdits, ANewWorkflowPresetGetsAConfigureStepWithTheFirstVisibleConfigurePreset) {
    const auto text = presets::add_preset(Version2File, PresetKind::Workflow, "ci");

    ASSERT_TRUE(text.has_value()) << text.error();
    EXPECT_EQ(Json::parse(*text).at("workflowPresets"),
              Json::parse(R"([{"name": "ci", "steps": [{"type": "configure", "name": "debug"}]}])"));
}

TEST(PresetEdits, ANewPresetOfAKindThatNeedsANewerVersionRaisesIt) {
    const std::string version1 = R"({"version": 1, "configurePresets": [{"name": "a", "binaryDir": "b"}]})";

    const auto build = presets::add_preset(version1, PresetKind::Build, "b");
    const auto package = presets::add_preset(version1, PresetKind::Package, "p");
    const auto configure = presets::add_preset(version1, PresetKind::Configure, "c");

    ASSERT_TRUE(build.has_value()) << build.error();
    ASSERT_TRUE(package.has_value()) << package.error();
    ASSERT_TRUE(configure.has_value()) << configure.error();
    EXPECT_EQ(Json::parse(*build).at("version"), 2);
    EXPECT_EQ(Json::parse(*package).at("version"), 6);
    EXPECT_EQ(Json::parse(*configure).at("version"), 3);
}

TEST(PresetEdits, ANameAlreadyUsedInTheKindIsRefusedWithAMessage) {
    const auto text = presets::add_preset(Version2File, PresetKind::Configure, "debug");

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("debug"), std::string::npos);
}

TEST(PresetEdits, ANameUsedInAnotherKindIsAccepted) {
    const auto text = presets::add_preset(Version2File, PresetKind::Build, "debug");

    ASSERT_TRUE(text.has_value()) << text.error();
}

TEST(PresetEdits, AcceptanceFromEmptyConfigureAndWorkflowThenBinaryDirThenToolchainFile) {
    const auto configure = presets::add_preset("", PresetKind::Configure, "dev");
    ASSERT_TRUE(configure.has_value()) << configure.error();
    const auto workflow = presets::add_preset(*configure, PresetKind::Workflow, "ci");
    ASSERT_TRUE(workflow.has_value()) << workflow.error();
    EXPECT_EQ(Json::parse(*workflow).at("version"), 6);
    EXPECT_EQ(Json::parse(*workflow).at("workflowPresets"),
              Json::parse(R"([{"name": "ci", "steps": [{"type": "configure", "name": "dev"}]}])"));

    const auto binary_dir = presets::apply_field_change(Version2File, set_debug({"binaryDir"}, "out"));
    ASSERT_TRUE(binary_dir.has_value()) << binary_dir.error();
    EXPECT_EQ(Json::parse(*binary_dir).at("version"), 2);

    const auto toolchain = presets::apply_field_change(*binary_dir, set_debug({"toolchainFile"}, "tc.cmake"));
    ASSERT_TRUE(toolchain.has_value()) << toolchain.error();
    EXPECT_EQ(Json::parse(*toolchain).at("version"), 3);
    EXPECT_EQ(debug_of(*toolchain).at("binaryDir"), "out");
}

TEST(PresetEdits, AnEmptyOrBlankPresetNameIsRefusedWithAMessage) {
    const std::string text = R"({"version": 6, "configurePresets": [{"name": "a"}]})";
    for (const auto kind : {PresetKind::Configure, PresetKind::Build, PresetKind::Workflow}) {
        for (const std::string_view name : {"", "  \t"}) {
            const auto result = presets::add_preset(text, kind, name);

            ASSERT_FALSE(result.has_value()) << *result;
            EXPECT_EQ(result.error(), "a preset needs a name");
        }
    }
}
