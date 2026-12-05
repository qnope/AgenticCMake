#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QString>
#include <QStringList>
#include <gtest/gtest.h>

#include "model/preset_details_model.h"
#include "preset_details_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::model::preset_details_test;

TEST(PresetDetailsModel, SettingAValueAsksTheFieldChange) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_TRUE(details.model.setData(value_of(details.model, "jobs"), "8", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    const auto& change = details.changes.front();
    EXPECT_EQ(change.kind, PresetKind::Build);
    EXPECT_EQ(change.preset, "dev");
    EXPECT_EQ(change.path, (std::vector<std::string>{"jobs"}));
    EXPECT_EQ(change.value, std::optional<Json>{8});
}

TEST(PresetDetailsModel, SettingAListSplitsItAtTheSemicolons) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_TRUE(details.model.setData(value_of(details.model, "targets"), "app;tests", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().value, std::optional<Json>{Json::array({"app", "tests"})});
}

TEST(PresetDetailsModel, SettingAListTrimsItsEntriesAndDropsTheEmptyOnes) {
    Details details{{entry(PresetKind::Package, "pack")}, PresetKind::Package, "pack"};
    EXPECT_TRUE(details.model.setData(value_of(details.model, "configurations"), "Release; Debug", Qt::EditRole));
    EXPECT_TRUE(details.model.setData(value_of(details.model, "generators"), " TGZ ; ;ZIP ;", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 2U);
    EXPECT_EQ(details.changes[0].value, std::optional<Json>{Json::array({"Release", "Debug"})});
    EXPECT_EQ(details.changes[1].value, std::optional<Json>{Json::array({"TGZ", "ZIP"})});
}

TEST(PresetDetailsModel, SettingTheSameListWithBlanksAsksNoChange) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    details.model.setData(value_of(details.model, "targets"), "app ; lib", Qt::EditRole);
    EXPECT_TRUE(details.changes.empty());
}

TEST(PresetDetailsModel, SettingAStringListFieldToItsOwnValueAsksNoChange) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    details.model.setData(value_of(details.model, "inherits"), "base", Qt::EditRole);
    EXPECT_TRUE(details.changes.empty());
}

TEST(PresetDetailsModel, SettingOneOtherEntryInAStringListFieldKeepsItAString) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_TRUE(details.model.setData(value_of(details.model, "inherits"), " other ", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"inherits"}));
    EXPECT_EQ(details.changes.front().value, std::optional<Json>{"other"});
}

TEST(PresetDetailsModel, CheckingABoxAsksTheFieldChange) {
    Details details{{entry(PresetKind::Test, "unit")}, PresetKind::Test, "unit"};
    EXPECT_TRUE(details.model.setData(value_of(details.model, "output.outputOnFailure"), Qt::Checked,
                                      Qt::CheckStateRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"output", "outputOnFailure"}));
    EXPECT_EQ(details.changes.front().value, std::optional<Json>{true});
}

TEST(PresetDetailsModel, SettingANestedTextAsksTheChangeOfItsPath) {
    Details details{{entry(PresetKind::Test, "unit")}, PresetKind::Test, "unit"};
    EXPECT_TRUE(details.model.setData(value_of(details.model, "filter.include.name"), "core", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"filter", "include", "name"}));
    EXPECT_EQ(details.changes.front().value, std::optional<Json>{"core"});
}

TEST(PresetDetailsModel, SettingAnEnvironmentEntryAsksTheChangeOfTheEntry) {
    Details details{{entry(PresetKind::Configure, "debug", Json{{"environment", Json{{"CC", "gcc"}}}})},
                    PresetKind::Configure, "debug"};
    const auto environment = value_of(details.model, "environment").siblingAtColumn(0);
    EXPECT_TRUE(details.model.setData(value_of(details.model, "CC", environment), "clang", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"environment", "CC"}));
    EXPECT_EQ(details.changes.front().value, std::optional<Json>{"clang"});
}

TEST(PresetDetailsModel, SettingATypedCacheVariableKeepsItsType) {
    const Json variables{{"CMAKE_BUILD_TYPE", Json{{"type", "STRING"}, {"value", "Debug"}}}};
    Details details{{entry(PresetKind::Configure, "debug", Json{{"cacheVariables", variables}})},
                    PresetKind::Configure, "debug"};
    const auto cache = value_of(details.model, "cacheVariables").siblingAtColumn(0);
    EXPECT_TRUE(
        details.model.setData(value_of(details.model, "CMAKE_BUILD_TYPE:STRING", cache), "Release", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"cacheVariables", "CMAKE_BUILD_TYPE"}));
    EXPECT_EQ(details.changes.front().value, (std::optional<Json>{Json{{"type", "STRING"}, {"value", "Release"}}}));
}

TEST(PresetDetailsModel, SettingAnOwnValueThatOverridesAnInheritedOneBackToEmptyRemovesIt) {
    auto presets = build_presets();
    presets.back().preset.fields["jobs"] = 2;
    Details details{std::move(presets), PresetKind::Build, "dev"};
    EXPECT_TRUE(details.model.setData(value_of(details.model, "jobs"), "", Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"jobs"}));
    EXPECT_EQ(details.changes.front().value, std::nullopt);
}

TEST(PresetDetailsModel, EmptyOnAnInheritedValueAsksNoChange) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    details.model.setData(value_of(details.model, "jobs"), "", Qt::EditRole);
    EXPECT_TRUE(details.changes.empty());
}

TEST(PresetDetailsModel, InvalidNumberIsRefused) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_FALSE(details.model.setData(value_of(details.model, "jobs"), "many", Qt::EditRole));
    EXPECT_TRUE(details.changes.empty());
}

TEST(PresetDetailsModel, PresetOfTheMainFileIsEditableAndShowsNoFile) {
    const Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_TRUE(any_cell_editable_or_checkable(details.model));
    EXPECT_TRUE(details.model.flags(value_of(details.model, "jobs")).testFlag(Qt::ItemIsEditable));
    EXPECT_TRUE(details.model.included_file().isEmpty());
}

TEST(PresetDetailsModel, IncludedPresetHasNoEditableRowAndShowsItsFile) {
    Details details{{entry(PresetKind::Configure, "ci", Json{{"environment", Json{{"CC", "gcc"}}}}, IncludedFile)},
                    PresetKind::Configure, "ci"};
    EXPECT_FALSE(any_cell_editable_or_checkable(details.model));
    EXPECT_FALSE(details.model.setData(value_of(details.model, "binaryDir"), "out", Qt::EditRole));
    EXPECT_FALSE(details.model.setData(value_of(details.model, "hidden"), Qt::Checked, Qt::CheckStateRole));
    EXPECT_TRUE(details.changes.empty());
    EXPECT_EQ(details.model.included_file(), QString::fromStdString(IncludedFile.string()));
}

TEST(PresetDetailsModel, ReadOnlyModeHasNoEditableRow) {
    Details details{build_presets(), PresetKind::Build, "dev"};
    details.model.set_read_only(true);
    EXPECT_FALSE(any_cell_editable_or_checkable(details.model));
    EXPECT_FALSE(details.model.setData(value_of(details.model, "jobs"), "8", Qt::EditRole));
    EXPECT_TRUE(details.changes.empty());
}

TEST(PresetDetailsModel, NameAndFieldCellsAreNotEditable) {
    const Details details{build_presets(), PresetKind::Build, "dev"};
    EXPECT_FALSE(details.model.flags(value_of(details.model, "name")).testFlag(Qt::ItemIsEditable));
    EXPECT_FALSE(details.model.flags(value_of(details.model, "jobs").siblingAtColumn(0)).testFlag(Qt::ItemIsEditable));
}
