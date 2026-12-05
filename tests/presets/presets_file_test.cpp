#include "presets/presets_file.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace presets = agentic_cmake::presets;

namespace {

using presets::PresetKind;

const std::string ValidFile = R"({
  "version": 6,
  "include": ["common.json", "ci/more.json"],
  "configurePresets": [
    {"name": "base", "hidden": true, "generator": "Ninja"},
    {"name": "debug", "inherits": "base", "binaryDir": "${sourceDir}/build/debug",
     "cacheVariables": {"CMAKE_BUILD_TYPE": "Debug"}}
  ],
  "buildPresets": [
    {"name": "debug", "configurePreset": "debug", "jobs": 4}
  ],
  "workflowPresets": [
    {"name": "debug", "steps": [{"type": "configure", "name": "debug"}, {"type": "build", "name": "debug"}]}
  ]
}
)";

std::vector<std::string> names_of(const std::vector<presets::Preset>& list) {
    std::vector<std::string> names;
    for (const presets::Preset& preset : list) {
        names.push_back(preset.name);
    }
    return names;
}

} // namespace

TEST(PresetsFile, AValidFileGivesItsVersionIncludesAndPresetsInFileOrder) {
    const auto file = presets::read_presets_file(ValidFile);

    ASSERT_TRUE(file.has_value()) << file.error();
    EXPECT_EQ(file->version, 6);
    EXPECT_EQ(file->includes, (std::vector<std::string>{"common.json", "ci/more.json"}));
    EXPECT_EQ(names_of(file->of(PresetKind::Configure)), (std::vector<std::string>{"base", "debug"}));
    EXPECT_EQ(names_of(file->of(PresetKind::Build)), (std::vector<std::string>{"debug"}));
    EXPECT_EQ(names_of(file->of(PresetKind::Workflow)), (std::vector<std::string>{"debug"}));
}

TEST(PresetsFile, EachPresetKeepsItsOwnFields) {
    const auto file = presets::read_presets_file(ValidFile);

    ASSERT_TRUE(file.has_value()) << file.error();
    const presets::Preset& base = file->of(PresetKind::Configure).at(0);
    EXPECT_EQ(base.fields.at("hidden"), true);
    EXPECT_EQ(base.fields.at("generator"), "Ninja");
    EXPECT_FALSE(base.fields.contains("binaryDir"));
    const presets::Preset& debug = file->of(PresetKind::Configure).at(1);
    EXPECT_EQ(debug.fields.at("inherits"), "base");
    EXPECT_EQ(debug.fields.at("cacheVariables").at("CMAKE_BUILD_TYPE"), "Debug");
    EXPECT_FALSE(debug.fields.contains("generator"));
    EXPECT_EQ(file->of(PresetKind::Build).at(0).fields.at("jobs"), 4);
    EXPECT_EQ(file->of(PresetKind::Workflow).at(0).fields.at("steps").size(), 2U);
}

TEST(PresetsFile, AMissingKindGivesAnEmptyList) {
    const auto file = presets::read_presets_file(ValidFile);

    ASSERT_TRUE(file.has_value()) << file.error();
    EXPECT_TRUE(file->of(PresetKind::Test).empty());
    EXPECT_TRUE(file->of(PresetKind::Package).empty());
}

TEST(PresetsFile, AFileWithoutIncludeGivesAnEmptyIncludeList) {
    const auto file = presets::read_presets_file(R"({"version": 3})");

    ASSERT_TRUE(file.has_value()) << file.error();
    EXPECT_EQ(file->version, 3);
    EXPECT_TRUE(file->includes.empty());
    EXPECT_TRUE(file->of(PresetKind::Configure).empty());
}

TEST(PresetsFile, InvalidJsonGivesAnErrorWithoutException) {
    std::expected<presets::PresetsFile, std::string> file;
    EXPECT_NO_THROW(file = presets::read_presets_file(R"({"version": 6, "configurePresets": [)"));

    ASSERT_FALSE(file.has_value());
    EXPECT_NE(file.error().find("not valid JSON"), std::string::npos) << file.error();
}

TEST(PresetsFile, ARootThatIsNotAnObjectGivesAnError) {
    const auto file = presets::read_presets_file(R"([{"version": 6}])");

    ASSERT_FALSE(file.has_value());
    EXPECT_NE(file.error().find("not an object"), std::string::npos) << file.error();
}

TEST(PresetsFile, APresetWithoutNameGivesAnErrorThatNamesItsKind) {
    const auto file = presets::read_presets_file(R"({
  "version": 6,
  "configurePresets": [{"name": "debug"}],
  "testPresets": [{"configurePreset": "debug"}]
})");

    ASSERT_FALSE(file.has_value());
    EXPECT_NE(file.error().find("testPresets"), std::string::npos) << file.error();
    EXPECT_NE(file.error().find("name"), std::string::npos) << file.error();
}
