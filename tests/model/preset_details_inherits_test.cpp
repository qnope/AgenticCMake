#include <optional>
#include <string>
#include <vector>

#include <QModelIndex>
#include <QStringList>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/inherits_choices.h"
#include "model/preset_details_model.h"
#include "model/preset_details_rows.h"
#include "preset_details_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::model::preset_details_test;

namespace {

// The configure preset `p` inherits `base`; `child` inherits `p`; `shared` comes from an included file.
std::vector<PresetEntry> inherits_presets() {
    return {entry(PresetKind::Configure, "base"), entry(PresetKind::Configure, "other"),
            entry(PresetKind::Configure, "p", Json{{"inherits", "base"}, {"generator", "Ninja"}}),
            entry(PresetKind::Configure, "child", Json{{"inherits", "p"}}),
            entry(PresetKind::Configure, "shared", Json{{"inherits", "base"}}, IncludedFile)};
}

QModelIndex inherits_of(const PresetDetailsModel& model) { return value_of(model, "inherits"); }

bool editable(const PresetDetailsModel& model, const QModelIndex& index) {
    return model.flags(index).testFlag(Qt::ItemIsEditable);
}

}  // namespace

TEST(PresetDetailsInherits, TheInheritsRowOfAnEditablePresetIsEditedWithTheInheritsComboBox) {
    Details details{inherits_presets(), PresetKind::Configure, "p"};
    const auto index = inherits_of(details.model);
    EXPECT_EQ(details.model.node(index).editor, DetailEditor::Inherits);
    EXPECT_TRUE(editable(details.model, index));
}

TEST(PresetDetailsInherits, TheInheritsRowOffersThePresetsOfTheKindExceptThePresetAndItsChildren) {
    Details details{inherits_presets(), PresetKind::Configure, "p"};
    const auto items = details.model.data(inherits_of(details.model), PresetDetailsModel::InheritsItemsRole)
                           .value<std::vector<InheritsItem>>();
    EXPECT_EQ(items, (std::vector<InheritsItem>{{"base", true}, {"other", false}, {"shared", false}}));
}

TEST(PresetDetailsInherits, TheInheritsRowGivesTheCurrentParents) {
    Details details{inherits_presets(), PresetKind::Configure, "p"};
    EXPECT_EQ(details.model.data(inherits_of(details.model), PresetDetailsModel::ParentsRole).toStringList(),
              QStringList{"base"});
}

TEST(PresetDetailsInherits, TheInheritsRowOfAPresetOfAnIncludedFileIsNotEditable) {
    Details details{inherits_presets(), PresetKind::Configure, "shared"};
    EXPECT_FALSE(editable(details.model, inherits_of(details.model)));
}

TEST(PresetDetailsInherits, TheInheritsRowInReadOnlyModeIsNotEditable) {
    Details details{inherits_presets(), PresetKind::Configure, "p"};
    details.model.set_read_only(true);
    EXPECT_FALSE(editable(details.model, inherits_of(details.model)));
}

TEST(PresetDetailsInherits, SettingOtherParentsAsksOneFieldChangeOfInherits) {
    Details details{inherits_presets(), PresetKind::Configure, "p"};
    EXPECT_TRUE(details.model.setData(inherits_of(details.model), QStringList{"base", "other"}, Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().preset, "p");
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"inherits"}));
    EXPECT_EQ(details.changes.front().value, std::optional<Json>{Json::array({"base", "other"})});
}

TEST(PresetDetailsInherits, SettingTheSameParentsAsksNoChange) {
    Details details{inherits_presets(), PresetKind::Configure, "p"};
    details.model.setData(inherits_of(details.model), QStringList{"base"}, Qt::EditRole);
    EXPECT_TRUE(details.changes.empty());
}

TEST(PresetDetailsInherits, SettingTheSameParentsWrittenAsAListAsksNoChange) {
    Details details{{entry(PresetKind::Configure, "base"),
                     entry(PresetKind::Configure, "p", Json{{"inherits", Json::array({"base"})}})},
                    PresetKind::Configure,
                    "p"};
    details.model.setData(inherits_of(details.model), QStringList{"base"}, Qt::EditRole);
    EXPECT_TRUE(details.changes.empty());
}

TEST(PresetDetailsInherits, SettingNoParentAsksTheRemovalOfInherits) {
    Details details{inherits_presets(), PresetKind::Configure, "p"};
    EXPECT_TRUE(details.model.setData(inherits_of(details.model), QStringList{}, Qt::EditRole));
    ASSERT_EQ(details.changes.size(), 1U);
    EXPECT_EQ(details.changes.front().path, (std::vector<std::string>{"inherits"}));
    EXPECT_EQ(details.changes.front().value, std::nullopt);
}
