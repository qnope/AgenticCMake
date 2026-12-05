#include <gtest/gtest.h>

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "gui/new_preset_dialog.h"
#include "model/presets_list_model.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using presets::Json;
using presets::PresetKind;

namespace {

const std::string PresetsText = R"({"version": 6, "configurePresets": [{"name": "dev", "binaryDir": "b"}]})";

std::vector<model::PresetEntry> sample_entries() {
    return {{.kind = PresetKind::Configure,
             .preset = {.name = "dev", .fields = Json{{"name", "dev"}, {"binaryDir", "b"}}},
             .file = "CMakePresets.json"}};
}

NewPresetValidation validation(PresetKind kind, const std::string& name, const std::string& text = PresetsText) {
    return new_preset_validation({.entries = sample_entries(), .presets_text = text}, kind, name);
}

}  // namespace

TEST(NewPresetValidation, UnusedNameEnablesOkWithNoError) {
    const auto state = validation(PresetKind::Configure, "release");
    EXPECT_TRUE(state.ok_enabled);
    EXPECT_EQ(state.error, "");
}

TEST(NewPresetValidation, EmptyNameDisablesOk) {
    EXPECT_FALSE(validation(PresetKind::Configure, "").ok_enabled);
    EXPECT_FALSE(validation(PresetKind::Configure, "   ").ok_enabled);
}

TEST(NewPresetValidation, NameUsedInTheKindDisablesOkAndSaysWhy) {
    const auto state = validation(PresetKind::Configure, "dev");
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_NE(state.error, "");
}

TEST(NewPresetValidation, NameUsedInAnotherKindIsAccepted) {
    EXPECT_TRUE(validation(PresetKind::Build, "dev").ok_enabled);
}

TEST(NewPresetValidation, BuildPresetWithoutAConfigurePresetIsRefusedWithTheReason) {
    const auto state = new_preset_validation({}, PresetKind::Build, "fast");
    EXPECT_FALSE(state.ok_enabled);
    EXPECT_NE(state.error, "");
}

TEST(NewPresetValidation, FirstConfigurePresetOfAProjectWithoutPresetsFileIsAccepted) {
    EXPECT_TRUE(new_preset_validation({}, PresetKind::Configure, "dev").ok_enabled);
}

TEST(NewPresetKind, KindIndexFollowsTheOrderOfTheFileFormat) {
    EXPECT_EQ(new_preset_kind(0), PresetKind::Configure);
    EXPECT_EQ(new_preset_kind(1), PresetKind::Build);
    EXPECT_EQ(new_preset_kind(2), PresetKind::Test);
    EXPECT_EQ(new_preset_kind(3), PresetKind::Package);
    EXPECT_EQ(new_preset_kind(4), PresetKind::Workflow);
}
