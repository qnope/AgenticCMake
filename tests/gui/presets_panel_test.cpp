#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "gui/presets_panel.h"
#include "loader/presets_loader.h"
#include "model/presets_list_model.h"
#include "presets/preset_references.h"

using namespace agentic_cmake;
using namespace agentic_cmake::gui;
using model::PresetEntry;
using model::PresetsListModel;
using presets::Json;
using presets::PresetKind;

namespace {

PresetEntry entry(PresetKind kind, const std::string& name, Json fields = Json::object(),
                  std::string file = std::string{loader::PresetsFileName}) {
    fields["name"] = name;
    return PresetEntry{.kind = kind, .preset = {.name = name, .fields = std::move(fields)}, .file = std::move(file)};
}

// Configure: "dev", "base" (hidden), "ci" (of an included file); Build: "dev".
std::vector<PresetEntry> sample_entries() {
    return {entry(PresetKind::Configure, "dev"), entry(PresetKind::Configure, "base", Json{{"hidden", true}}),
            entry(PresetKind::Configure, "ci", Json::object(), "presets/ci.json"), entry(PresetKind::Build, "dev")};
}

PresetSelection selection_of(PresetKind kind, const std::string& name) {
    const PresetsListModel model{sample_entries()};
    return preset_selection(model, model.find_preset(kind, name));
}

constexpr PresetSelection MainPreset{.selected = true, .hidden = false, .in_presets_file = true};

}  // namespace

TEST(PresetSelection, PresetOfThePresetsFileIsSelectedAndNotHidden) {
    EXPECT_EQ(selection_of(PresetKind::Configure, "dev"), MainPreset);
}

TEST(PresetSelection, HiddenPresetIsSelectedAndHidden) {
    EXPECT_EQ(selection_of(PresetKind::Configure, "base"),
              (PresetSelection{.selected = true, .hidden = true, .in_presets_file = true}));
}

TEST(PresetSelection, PresetOfAnIncludedFileIsNotInThePresetsFile) {
    EXPECT_EQ(selection_of(PresetKind::Configure, "ci"),
              (PresetSelection{.selected = true, .hidden = false, .in_presets_file = false}));
}

TEST(PresetSelection, KindRowOrNoRowSelectsNoPreset) {
    const PresetsListModel model{sample_entries()};
    EXPECT_EQ(preset_selection(model, model.index(0, 0)), PresetSelection{});
    EXPECT_EQ(preset_selection(model, {}), PresetSelection{});
}

TEST(PresetButtons, VisiblePresetOfThePresetsFileInANormalProjectEnablesEveryButton) {
    EXPECT_EQ(preset_buttons(MainPreset, {}),
              (PresetButtons{.use = true, .add = true, .rename = true, .remove = true}));
}

TEST(PresetButtons, HiddenPresetCannotBeUsed) {
    const PresetSelection hidden{.selected = true, .hidden = true, .in_presets_file = true};
    EXPECT_EQ(preset_buttons(hidden, {}), (PresetButtons{.use = false, .add = true, .rename = true, .remove = true}));
}

TEST(PresetButtons, PresetOfAnIncludedFileCanBeUsedButNotRenamedNorDeleted) {
    const PresetSelection included{.selected = true, .hidden = false, .in_presets_file = false};
    EXPECT_EQ(preset_buttons(included, {}),
              (PresetButtons{.use = true, .add = true, .rename = false, .remove = false}));
}

TEST(PresetButtons, NoSelectedPresetEnablesOnlyNew) {
    EXPECT_EQ(preset_buttons(PresetSelection{}, {}),
              (PresetButtons{.use = false, .add = true, .rename = false, .remove = false}));
}

TEST(PresetButtons, ReadOnlyProjectEnablesNoButton) {
    EXPECT_EQ(preset_buttons(MainPreset, {.read_only = true}), PresetButtons{});
}

TEST(PresetButtons, RunningCommandDisablesOnlyUse) {
    EXPECT_EQ(preset_buttons(MainPreset, {.running = true}),
              (PresetButtons{.use = false, .add = true, .rename = true, .remove = true}));
}

TEST(DeleteConfirmation, ListsThePresetsThatReferenceThePreset) {
    const std::vector<presets::PresetReference> references{{.kind = PresetKind::Configure, .name = "child"},
                                                            {.kind = PresetKind::Build, .name = "fast"},
                                                            {.kind = PresetKind::Workflow, .name = "all"}};
    const auto text = delete_confirmation_text(PresetKind::Configure, "dev", references);
    EXPECT_TRUE(text.contains("dev"));
    for (const char* line : {"Configure preset \"child\"", "Build preset \"fast\"", "Workflow preset \"all\""}) {
        EXPECT_TRUE(text.contains(line)) << text.toStdString();
    }
    EXPECT_LT(text.indexOf("child"), text.indexOf("fast"));
    EXPECT_LT(text.indexOf("fast"), text.indexOf("all"));
}

TEST(DeleteConfirmation, PresetWithoutReferenceAsksOnlyForTheDelete) {
    const auto text = delete_confirmation_text(PresetKind::Build, "fast", {});
    EXPECT_TRUE(text.contains("Build preset \"fast\"")) << text.toStdString();
    EXPECT_FALSE(text.contains("reference")) << text.toStdString();
}

TEST(DeleteConfirmation, ReferencesComeFromThePresetsText) {
    const std::string text = R"({"version": 6,
      "configurePresets": [{"name": "dev", "binaryDir": "b"}, {"name": "child", "inherits": "dev"}],
      "buildPresets": [{"name": "fast", "configurePreset": "dev"}]})";
    const auto confirmation = delete_confirmation(text, PresetKind::Configure, "dev");
    EXPECT_TRUE(confirmation.contains("Configure preset \"child\"")) << confirmation.toStdString();
    EXPECT_TRUE(confirmation.contains("Build preset \"fast\"")) << confirmation.toStdString();
}

TEST(PresetsPanelState, NoPresetsFileInANormalProjectShowsNoPresetsAndCreateAPreset) {
    EXPECT_EQ(presets_panel_state({.has_presets_file = false, .read_only = false}),
              (PresetsPanelState{.list = false, .no_presets = true, .create = true}));
}

TEST(PresetsPanelState, NoPresetsFileInReadOnlyShowsNoPresetsWithoutCreate) {
    EXPECT_EQ(presets_panel_state({.has_presets_file = false, .read_only = true}),
              (PresetsPanelState{.list = false, .no_presets = true, .create = false}));
}

TEST(PresetsPanelState, PresetsFileShowsTheList) {
    EXPECT_EQ(presets_panel_state({.has_presets_file = true, .read_only = false}),
              (PresetsPanelState{.list = true, .no_presets = false, .create = false}));
    EXPECT_EQ(presets_panel_state({.has_presets_file = true, .read_only = true}),
              (PresetsPanelState{.list = true, .no_presets = false, .create = false}));
}

TEST(PresetEntries, LoadedPresetsGiveOneEntryPerPresetByKindWithItsFile) {
    loader::LoadedPresets loaded;
    loaded.presets[0] = {{.preset = {.name = "dev", .fields = Json::object()}, .file = "CMakePresets.json"},
                         {.preset = {.name = "ci", .fields = Json::object()}, .file = "presets/ci.json"}};
    loaded.presets[4] = {{.preset = {.name = "all", .fields = Json::object()}, .file = "CMakePresets.json"}};
    const auto entries = preset_entries(loaded);
    ASSERT_EQ(entries.size(), 3U);
    EXPECT_EQ(entries[0].kind, PresetKind::Configure);
    EXPECT_EQ(entries[0].preset.name, "dev");
    EXPECT_EQ(entries[1].file, "presets/ci.json");
    EXPECT_EQ(entries[2].kind, PresetKind::Workflow);
    EXPECT_EQ(entries[2].preset.name, "all");
}
