#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <gtest/gtest.h>

#include "model/presets_list_model.h"
#include "presets/presets_file.h"

using namespace agentic_cmake::model;
using agentic_cmake::presets::Json;
using agentic_cmake::presets::Preset;
using agentic_cmake::presets::PresetKind;

namespace {

const std::filesystem::path MainFile{"/dev/app/CMakePresets.json"};
const std::filesystem::path IncludedFile{"/dev/app/cmake/more.json"};

PresetEntry entry(PresetKind kind, const std::string& name, Json fields = Json::object(),
                  std::filesystem::path file = MainFile) {
    fields["name"] = name;
    return PresetEntry{.kind = kind, .preset = Preset{.name = name, .fields = std::move(fields)}, .file = file};
}

QString text(const PresetsListModel& model, const QModelIndex& index) {
    return model.data(index, Qt::DisplayRole).toString();
}

std::vector<QString> children_texts(const PresetsListModel& model, const QModelIndex& parent = {}) {
    std::vector<QString> texts;
    for (int row = 0; row < model.rowCount(parent); ++row) {
        texts.push_back(text(model, model.index(row, 0, parent)));
    }
    return texts;
}

}  // namespace

TEST(PresetsListModel, HasOneRowPerKindThatHasPresetsInTheOrderOfTheKinds) {
    const PresetsListModel model{{entry(PresetKind::Workflow, "all"), entry(PresetKind::Test, "unit"),
                                  entry(PresetKind::Configure, "debug"), entry(PresetKind::Test, "slow")}};
    EXPECT_EQ(children_texts(model), (std::vector<QString>{"Configure", "Test", "Workflow"}));
}

TEST(PresetsListModel, HasNoRowWithoutPresets) {
    const PresetsListModel model{{}};
    EXPECT_EQ(model.rowCount(), 0);
}

TEST(PresetsListModel, ListsThePresetsOfAKindInFileOrderMainFileFirst) {
    const PresetsListModel model{{entry(PresetKind::Build, "zeta"), entry(PresetKind::Configure, "debug"),
                                  entry(PresetKind::Build, "alpha"),
                                  entry(PresetKind::Build, "included", Json::object(), IncludedFile)}};
    const auto build = model.index(1, 0);
    EXPECT_EQ(children_texts(model, build), (std::vector<QString>{"zeta", "alpha", "included"}));
}

TEST(PresetsListModel, ShowsTheDisplayNameWhenThereIsOne) {
    const PresetsListModel model{{entry(PresetKind::Configure, "debug", Json{{"displayName", "Debug build"}}),
                                  entry(PresetKind::Configure, "release")}};
    EXPECT_EQ(children_texts(model, model.index(0, 0)), (std::vector<QString>{"Debug build", "release"}));
}

TEST(PresetsListModel, GivesTheEntryOfAPresetRowAndNoneForAKindRow) {
    const PresetsListModel model{{entry(PresetKind::Configure, "debug", Json::object(), IncludedFile)}};
    const auto kind_row = model.index(0, 0);
    EXPECT_EQ(model.entry(kind_row), nullptr);
    const auto* preset = model.entry(model.index(0, 0, kind_row));
    ASSERT_NE(preset, nullptr);
    EXPECT_EQ(preset->preset.name, "debug");
    EXPECT_EQ(preset->kind, PresetKind::Configure);
    EXPECT_EQ(preset->file, IncludedFile);
}

TEST(PresetsListModel, HiddenPresetIsGrey) {
    const PresetsListModel model{{entry(PresetKind::Configure, "base", Json{{"hidden", true}}),
                                  entry(PresetKind::Configure, "debug", Json{{"hidden", false}})}};
    const auto configure = model.index(0, 0);
    EXPECT_TRUE(model.data(model.index(0, 0, configure), Qt::ForegroundRole).toBool());
    EXPECT_FALSE(model.data(model.index(1, 0, configure), Qt::ForegroundRole).toBool());
    EXPECT_FALSE(model.data(configure, Qt::ForegroundRole).toBool());
}

TEST(PresetsListModel, ActiveConfigurePresetIsBold) {
    const PresetsListModel model{{entry(PresetKind::Configure, "debug"), entry(PresetKind::Configure, "release"),
                                  entry(PresetKind::Build, "release")},
                                 "release"};
    const auto configure = model.index(0, 0);
    EXPECT_FALSE(model.data(model.index(0, 0, configure), Qt::FontRole).toBool());
    EXPECT_TRUE(model.data(model.index(1, 0, configure), Qt::FontRole).toBool());
    EXPECT_FALSE(model.data(model.index(0, 0, model.index(1, 0)), Qt::FontRole).toBool());
}

TEST(PresetsListModel, KindsHiddenIncludedAndActiveTogether) {
    const PresetsListModel model{{entry(PresetKind::Configure, "base", Json{{"hidden", true}}),
                                  entry(PresetKind::Configure, "debug", Json{{"displayName", "Debug"}}),
                                  entry(PresetKind::Build, "build-debug"),
                                  entry(PresetKind::Configure, "ci", Json::object(), IncludedFile),
                                  entry(PresetKind::Test, "unit")},
                                 "debug"};
    EXPECT_EQ(children_texts(model), (std::vector<QString>{"Configure", "Build", "Test"}));
    const auto configure = model.index(0, 0);
    EXPECT_EQ(children_texts(model, configure), (std::vector<QString>{"base", "Debug", "ci"}));
    EXPECT_TRUE(model.data(model.index(0, 0, configure), Qt::ForegroundRole).toBool());
    EXPECT_TRUE(model.data(model.index(1, 0, configure), Qt::FontRole).toBool());
}

TEST(PresetsListModel, FindsAPresetByKindAndName) {
    const PresetsListModel model{{entry(PresetKind::Configure, "release"), entry(PresetKind::Build, "release")}};
    const auto found = model.find_preset(PresetKind::Build, "release");
    ASSERT_TRUE(found.isValid());
    EXPECT_EQ(found.parent(), model.index(1, 0));
    EXPECT_FALSE(model.find_preset(PresetKind::Test, "release").isValid());
}
