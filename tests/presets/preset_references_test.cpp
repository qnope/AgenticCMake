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
using presets::PresetReference;

} // namespace

TEST(PresetReferences, RenameAConfigurePresetRenamesItAndEveryReferenceToIt) {
    const auto text = presets::rename_preset(DevFile, PresetKind::Configure, "dev", "develop");

    ASSERT_TRUE(text.has_value()) << text.error();
    const Json root = json_of(*text);
    EXPECT_EQ(names_in(root, "configurePresets"), (std::vector<std::string>{"develop", "child", "both", "base"}));
    EXPECT_EQ(preset_named(root, "configurePresets", "child").at("inherits"), "develop");
    EXPECT_EQ(preset_named(root, "configurePresets", "both").at("inherits"), Json::parse(R"(["base", "develop"])"));
    EXPECT_EQ(preset_named(root, "buildPresets", "dev").at("configurePreset"), "develop");
    EXPECT_EQ(preset_named(root, "buildPresets", "other").at("configurePreset"), "base");
    EXPECT_EQ(preset_named(root, "testPresets", "dev").at("configurePreset"), "develop");
    EXPECT_EQ(preset_named(root, "packagePresets", "pack").at("configurePreset"), "develop");
    EXPECT_EQ(preset_named(root, "workflowPresets", "all").at("steps"), Json::parse(R"([
      {"type": "configure", "name": "develop"},
      {"type": "build", "name": "dev"},
      {"type": "test", "name": "dev"}
    ])"));
}

TEST(PresetReferences, RenameABuildPresetRenamesOnlyTheReferencesOfItsKind) {
    const auto text = presets::rename_preset(DevFile, PresetKind::Build, "dev", "fast");

    ASSERT_TRUE(text.has_value()) << text.error();
    const Json root = json_of(*text);
    EXPECT_EQ(names_in(root, "buildPresets"), (std::vector<std::string>{"fast", "other"}));
    EXPECT_EQ(names_in(root, "configurePresets"), (std::vector<std::string>{"dev", "child", "both", "base"}));
    EXPECT_EQ(preset_named(root, "configurePresets", "child").at("inherits"), "dev");
    EXPECT_EQ(preset_named(root, "testPresets", "dev").at("configurePreset"), "dev");
    EXPECT_EQ(preset_named(root, "workflowPresets", "all").at("steps"), Json::parse(R"([
      {"type": "configure", "name": "dev"},
      {"type": "build", "name": "fast"},
      {"type": "test", "name": "dev"}
    ])"));
}

TEST(PresetReferences, RenameKeepsKeyOrderUnknownFieldsAndWritesTwoSpaceIndentedTextWithAFinalNewline) {
    const std::string text = R"({"version": 6, "configurePresets": [{"name": "a", "zeta": 1, "alpha": 2}]})";

    const auto renamed = presets::rename_preset(text, PresetKind::Configure, "a", "b");

    ASSERT_TRUE(renamed.has_value()) << renamed.error();
    EXPECT_EQ(*renamed, R"({
  "version": 6,
  "configurePresets": [
    {
      "name": "b",
      "zeta": 1,
      "alpha": 2
    }
  ]
}
)");
}

TEST(PresetReferences, RenameToANameUsedInTheSameKindIsRefusedWithAMessage) {
    const auto text = presets::rename_preset(DevFile, PresetKind::Configure, "dev", "base");

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("base"), std::string::npos) << text.error();
}

TEST(PresetReferences, RenameToAnEmptyNameIsRefusedWithAMessage) {
    const auto text = presets::rename_preset(DevFile, PresetKind::Configure, "dev", "");

    ASSERT_FALSE(text.has_value());
    EXPECT_NE(text.error().find("name"), std::string::npos) << text.error();
}

TEST(PresetReferences, RenameToANameUsedOnlyInAnotherKindIsAccepted) {
    const auto text = presets::rename_preset(DevFile, PresetKind::Build, "dev", "other_kind_name");
    const auto to_configure_name = presets::rename_preset(DevFile, PresetKind::Test, "dev", "child");

    EXPECT_TRUE(text.has_value());
    ASSERT_TRUE(to_configure_name.has_value()) << to_configure_name.error();
    EXPECT_EQ(names_in(json_of(*to_configure_name), "testPresets"), (std::vector<std::string>{"child"}));
}

TEST(PresetReferences, RenameOfAnUnknownPresetOrOfAnInvalidTextGivesAMessage) {
    const auto unknown = presets::rename_preset(DevFile, PresetKind::Configure, "nope", "other");
    const auto invalid = presets::rename_preset("not json", PresetKind::Configure, "dev", "other");

    ASSERT_FALSE(unknown.has_value());
    EXPECT_NE(unknown.error().find("nope"), std::string::npos) << unknown.error();
    EXPECT_FALSE(invalid.has_value());
}

TEST(PresetReferences, TheReferencesOfAConfigurePresetAreListedByKindAndName) {
    const auto references = presets::preset_references(DevFile, PresetKind::Configure, "dev");

    ASSERT_TRUE(references.has_value()) << references.error();
    EXPECT_EQ(*references, (std::vector<PresetReference>{
                               {.kind = PresetKind::Configure, .name = "child"},
                               {.kind = PresetKind::Configure, .name = "both"},
                               {.kind = PresetKind::Build, .name = "dev"},
                               {.kind = PresetKind::Test, .name = "dev"},
                               {.kind = PresetKind::Package, .name = "pack"},
                               {.kind = PresetKind::Workflow, .name = "all"},
                           }));
}

TEST(PresetReferences, TheReferencesOfABuildPresetAreItsInheritsAndWorkflowSteps) {
    const std::string text = R"({"version": 6,
      "buildPresets": [{"name": "b"}, {"name": "c", "inherits": "b"}],
      "workflowPresets": [{"name": "w", "steps": [{"type": "configure", "name": "b"}]},
                          {"name": "x", "steps": [{"type": "build", "name": "b"}]}]})";

    const auto references = presets::preset_references(text, PresetKind::Build, "b");

    ASSERT_TRUE(references.has_value()) << references.error();
    EXPECT_EQ(*references, (std::vector<PresetReference>{
                               {.kind = PresetKind::Build, .name = "c"},
                               {.kind = PresetKind::Workflow, .name = "x"},
                           }));
}

TEST(PresetReferences, APresetWithoutReferencesHasAnEmptyList) {
    const auto references = presets::preset_references(DevFile, PresetKind::Package, "pack");

    ASSERT_TRUE(references.has_value()) << references.error();
    EXPECT_TRUE(references->empty());
}
