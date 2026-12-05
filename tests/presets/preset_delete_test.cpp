#include "presets/preset_references.h"
#include "preset_references_fixtures.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace presets = agentic_cmake::presets;

namespace {

using namespace presets::fixtures;
using presets::Json;
using presets::PresetKind;

// The acceptance criterion A1: "dev" is inherited by a hidden and two other
// configure presets, and named by a build, a test preset and a workflow.
const std::string A1File = R"({
  "version": 6,
  "configurePresets": [
    {"name": "dev", "binaryDir": "${sourceDir}/build/${presetName}"},
    {"name": "other", "hidden": true, "inherits": "dev"},
    {"name": "child", "inherits": ["dev", "other"]},
    {"name": "solo", "inherits": ["dev"], "binaryDir": "b"}
  ],
  "buildPresets": [{"name": "b", "configurePreset": "dev", "jobs": 2}],
  "testPresets": [{"name": "t", "configurePreset": "dev"}],
  "workflowPresets": [{"name": "w", "steps": [{"type": "configure", "name": "dev"}, {"type": "build", "name": "b"}, {"type": "test", "name": "t"}]}]
}
)";

// The presets of this repository, without their settings.
const std::string RepositoryFile = R"({
  "version": 11,
  "configurePresets": [
    {"name": "base", "hidden": true, "generator": "Ninja"},
    {"name": "debug", "inherits": "base"},
    {"name": "release", "inherits": "base"},
    {"name": "test", "inherits": "base"}
  ],
  "buildPresets": [
    {"name": "debug", "configurePreset": "debug"},
    {"name": "release", "configurePreset": "release"},
    {"name": "test", "configurePreset": "test"}
  ],
  "testPresets": [
    {"name": "base", "hidden": true, "output": {"outputOnFailure": true}},
    {"name": "debug", "inherits": "base", "configurePreset": "debug"},
    {"name": "test", "inherits": "base", "configurePreset": "test"}
  ],
  "packagePresets": [
    {"name": "release", "configurePreset": "release", "configurations": ["Release"]}
  ],
  "workflowPresets": [
    {"name": "debug", "steps": [
      {"type": "configure", "name": "debug"}, {"type": "build", "name": "debug"}, {"type": "test", "name": "debug"}]},
    {"name": "release", "steps": [
      {"type": "configure", "name": "release"}, {"type": "build", "name": "release"}, {"type": "package", "name": "release"}]},
    {"name": "test", "steps": [
      {"type": "configure", "name": "test"}, {"type": "build", "name": "test"}, {"type": "test", "name": "test"}]}
  ]
}
)";

// What `cmake --list-presets=all` checks of the references: a build, test or
// package preset that is not hidden has a configurePreset, and a workflow
// starts with a configure step.
bool accepted_by_cmake(const Json& root) {
    for (const std::string_view key : {"buildPresets", "testPresets", "packagePresets"}) {
        for (const Json& preset : presets_at(root, key)) {
            if (!preset.value("hidden", false) && !preset.contains("configurePreset")) {
                return false;
            }
        }
    }
    for (const Json& workflow : presets_at(root, "workflowPresets")) {
        const Json steps = workflow.value("steps", Json::array());
        if (steps.empty() || steps.front().value("type", "") != "configure") {
            return false;
        }
    }
    return true;
}

} // namespace

TEST(PresetReferences, DeleteRemovesThePresetAndEveryReferenceToIt) {
    const auto text = presets::delete_preset(DevFile, PresetKind::Configure, "dev");

    ASSERT_TRUE(text.has_value()) << text.error();
    const Json root = json_of(*text);
    EXPECT_EQ(names_in(root, "configurePresets"), (std::vector<std::string>{"child", "both", "base"}));
    EXPECT_EQ(preset_named(root, "configurePresets", "child"), Json::parse(R"({"name": "child", "unknownField": 1})"));
    EXPECT_EQ(preset_named(root, "configurePresets", "both").at("inherits"), Json::parse(R"(["base"])"));
    EXPECT_EQ(names_in(root, "buildPresets"), (std::vector<std::string>{"other"}));
    EXPECT_EQ(preset_named(root, "buildPresets", "other").at("configurePreset"), "base");
    EXPECT_TRUE(names_in(root, "testPresets").empty());
    EXPECT_TRUE(names_in(root, "packagePresets").empty());
    EXPECT_TRUE(names_in(root, "workflowPresets").empty());
    EXPECT_TRUE(accepted_by_cmake(root));
}

TEST(PresetReferences, DeleteOfTheConfigurePresetOfAcceptanceA1LeavesAFileThatCMakeAccepts) {
    const auto text = presets::delete_preset(A1File, PresetKind::Configure, "dev");

    ASSERT_TRUE(text.has_value()) << text.error();
    const Json root = json_of(*text);
    EXPECT_EQ(root.at("configurePresets"), Json::parse(R"([
      {"name": "other", "hidden": true},
      {"name": "child", "inherits": ["other"]},
      {"name": "solo", "binaryDir": "b"}
    ])"));
    EXPECT_TRUE(names_in(root, "buildPresets").empty());
    EXPECT_TRUE(names_in(root, "testPresets").empty());
    EXPECT_TRUE(names_in(root, "workflowPresets").empty());
    EXPECT_TRUE(accepted_by_cmake(root));
}

TEST(PresetReferences, DeleteOfAConfigurePresetOfTheRepositoryPresetsLeavesAFileThatCMakeAccepts) {
    const auto text = presets::delete_preset(RepositoryFile, PresetKind::Configure, "debug");

    ASSERT_TRUE(text.has_value()) << text.error();
    const Json root = json_of(*text);
    EXPECT_EQ(names_in(root, "configurePresets"), (std::vector<std::string>{"base", "release", "test"}));
    EXPECT_EQ(names_in(root, "buildPresets"), (std::vector<std::string>{"release", "test"}));
    EXPECT_EQ(names_in(root, "testPresets"), (std::vector<std::string>{"base", "test"}));
    EXPECT_EQ(names_in(root, "packagePresets"), (std::vector<std::string>{"release"}));
    EXPECT_EQ(names_in(root, "workflowPresets"), (std::vector<std::string>{"release", "test"}));
    EXPECT_TRUE(accepted_by_cmake(root));
}

TEST(PresetReferences, DeleteOfAConfigurePresetOnlyRemovesTheKeyOfAHiddenPresetThatNamesIt) {
    const std::string text = R"({"version": 6,
      "configurePresets": [{"name": "c"}, {"name": "d"}],
      "buildPresets": [{"name": "hb", "hidden": true, "configurePreset": "c", "jobs": 2},
                       {"name": "b", "inherits": "hb", "configurePreset": "d"}]})";

    const auto deleted = presets::delete_preset(text, PresetKind::Configure, "c");

    ASSERT_TRUE(deleted.has_value()) << deleted.error();
    EXPECT_EQ(json_of(*deleted).at("buildPresets"), Json::parse(R"([
      {"name": "hb", "hidden": true, "jobs": 2},
      {"name": "b", "inherits": "hb", "configurePreset": "d"}])"));
}

TEST(PresetReferences, DeleteRemovesAWorkflowWhoseFirstStepIsNoLongerAConfigureStep) {
    const std::string text = R"({"version": 6,
      "configurePresets": [{"name": "c"}, {"name": "d"}],
      "buildPresets": [{"name": "b", "configurePreset": "d"}],
      "workflowPresets": [{"name": "w", "steps": [{"type": "configure", "name": "c"}, {"type": "build", "name": "b"}]},
                          {"name": "x", "steps": [{"type": "configure", "name": "d"}, {"type": "build", "name": "b"}]}]})";

    const auto deleted = presets::delete_preset(text, PresetKind::Configure, "c");

    ASSERT_TRUE(deleted.has_value()) << deleted.error();
    const Json root = json_of(*deleted);
    EXPECT_EQ(names_in(root, "workflowPresets"), (std::vector<std::string>{"x"}));
    EXPECT_EQ(names_in(root, "buildPresets"), (std::vector<std::string>{"b"}));
    EXPECT_TRUE(accepted_by_cmake(root));
}

TEST(PresetReferences, DeleteOfABuildPresetKeepsAWorkflowThatStillStartsWithAConfigureStep) {
    const auto deleted = presets::delete_preset(RepositoryFile, PresetKind::Build, "release");

    ASSERT_TRUE(deleted.has_value()) << deleted.error();
    const Json root = json_of(*deleted);
    EXPECT_EQ(preset_named(root, "workflowPresets", "release").at("steps"), Json::parse(R"([
      {"type": "configure", "name": "release"},
      {"type": "package", "name": "release"}
    ])"));
    EXPECT_TRUE(accepted_by_cmake(root));
}

TEST(PresetReferences, DeleteRemovesAnInheritsListLeftEmpty) {
    const std::string text = R"({"version": 6, "configurePresets": [
      {"name": "a"}, {"name": "b", "inherits": ["a"], "generator": "Ninja"}]})";

    const auto deleted = presets::delete_preset(text, PresetKind::Configure, "a");

    ASSERT_TRUE(deleted.has_value()) << deleted.error();
    EXPECT_EQ(json_of(*deleted).at("configurePresets"), Json::parse(R"([{"name": "b", "generator": "Ninja"}])"));
}

TEST(PresetReferences, DeleteOfAnUnknownPresetGivesAMessage) {
    const auto deleted = presets::delete_preset(DevFile, PresetKind::Build, "nope");

    ASSERT_FALSE(deleted.has_value());
    EXPECT_NE(deleted.error().find("nope"), std::string::npos) << deleted.error();
}
