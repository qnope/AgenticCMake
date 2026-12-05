#include <cstddef>
#include <string_view>

#include <QModelIndex>
#include <QStringList>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/edit_commands.h"
#include "model/project.h"
#include "model/project_edits.h"
#include "model/target_details_model.h"
#include "target_details_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::model::target_details_test;

namespace {

bool editable(const TargetDetailsModel& model, const QModelIndex& index) {
    return model.flags(index).testFlag(Qt::ItemIsEditable);
}

Visibility pending_visibility(const EditSession& session, std::string_view target, std::size_t link) {
    return session.pending().project.find_target(target)->declared.links.at(link).visibility;
}

}  // namespace

TEST_F(EditableDetails, ValueAndVisibilityOfAnUnlockedValueAreEditable) {
    const TargetDetailsModel model{session_, "app"};
    const auto core = declared_value(model, "core");
    EXPECT_TRUE(editable(model, core));
    EXPECT_TRUE(editable(model, core.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(editable(model, model.index(0, 0)));
    EXPECT_FALSE(editable(model, core.parent()));
    const auto effective_core = model.index(0, 0, model.index(0, 0, model.index(1, 0)));
    EXPECT_FALSE(editable(model, effective_core));
}

TEST_F(EditableDetails, SettingTheVisibilityPushesTheEdit) {
    TargetDetailsModel model{session_, "app"};
    EXPECT_TRUE(model.setData(declared_value(model, "core").siblingAtColumn(VisibilityColumn), "PUBLIC"));
    EXPECT_TRUE(stack_.can_undo());
    EXPECT_EQ(pending_visibility(session_, "app", 0), Visibility::Public);
    EXPECT_EQ(cell(model, 0, VisibilityColumn, declared_value(model, "core").parent()), "PUBLIC");
}

TEST_F(EditableDetails, SettingTheValuePushesTheEdit) {
    TargetDetailsModel model{session_, "app"};
    EXPECT_TRUE(model.setData(declared_value(model, "core"), "base"));
    EXPECT_TRUE(stack_.can_undo());
    EXPECT_EQ(session_.pending().project.find_target("app")->declared.links.at(0).value, "base");
    EXPECT_TRUE(declared_value(model, "base").isValid());
}

TEST_F(EditableDetails, SettingTheSameValueOrVisibilityPushesNothing) {
    TargetDetailsModel model{session_, "app"};
    const auto core = declared_value(model, "core");
    EXPECT_TRUE(model.setData(core, "core"));
    EXPECT_TRUE(model.setData(core.siblingAtColumn(VisibilityColumn), "PRIVATE"));
    EXPECT_FALSE(stack_.can_undo());
}

TEST_F(EditableDetails, VisibilityAcceptsOnlyTheThreeKeywords) {
    TargetDetailsModel model{session_, "app"};
    const auto visibility = declared_value(model, "core").siblingAtColumn(VisibilityColumn);
    EXPECT_EQ(model.data(visibility, TargetDetailsModel::ChoicesRole).toStringList(),
              (QStringList{"PUBLIC", "PRIVATE", "INTERFACE"}));
    EXPECT_FALSE(model.setData(visibility, "STATIC"));
    EXPECT_FALSE(model.setData(visibility, ""));
    EXPECT_FALSE(stack_.can_undo());
    EXPECT_TRUE(model.setData(visibility, "INTERFACE"));
    EXPECT_EQ(pending_visibility(session_, "app", 0), Visibility::Interface);
}

TEST_F(EditableDetails, AnInterfaceLibraryAcceptsOnlyInterface) {
    TargetDetailsModel model{session_, "iface"};
    const auto visibility = declared_value(model, "inc").siblingAtColumn(VisibilityColumn);
    EXPECT_EQ(model.data(visibility, TargetDetailsModel::ChoicesRole).toStringList(), (QStringList{"INTERFACE"}));
    EXPECT_FALSE(model.setData(visibility, "PUBLIC"));
    EXPECT_FALSE(stack_.can_undo());
}

TEST_F(EditableDetails, ALockedValueIsNotEditableAndItsTooltipSaysWhy) {
    TargetDetailsModel model{session_, "app"};
    const auto defs = declared_value(model, "${DEFS}");
    EXPECT_FALSE(editable(model, defs));
    EXPECT_FALSE(editable(model, defs.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(model.setData(defs, "OTHER"));
    EXPECT_FALSE(stack_.can_undo());
    EXPECT_EQ(model.data(defs, Qt::ToolTipRole).toString(),
              "Written with a variable, a generator expression or a file set");
    EXPECT_EQ(model.data(defs.siblingAtColumn(VisibilityColumn), Qt::ToolTipRole).toString(),
              "Written with a variable, a generator expression or a file set");
    EXPECT_EQ(model.data(declared_value(model, "IN_IF"), Qt::ToolTipRole).toString(),
              "Written under a condition or in a function");
    EXPECT_EQ(model.data(declared_value(model, "ELSEWHERE"), Qt::ToolTipRole).toString(), "Written in another file");
    EXPECT_FALSE(model.data(declared_value(model, "core"), Qt::ToolTipRole).isValid());
}

TEST_F(EditableDetails, ThePendingChangedValueIsBoldUntilUndone) {
    TargetDetailsModel model{session_, "app"};
    EXPECT_FALSE(bold(model, declared_value(model, "core")));
    model.setData(declared_value(model, "core").siblingAtColumn(VisibilityColumn), "PUBLIC");
    const auto core = declared_value(model, "core");
    EXPECT_TRUE(bold(model, core));
    EXPECT_TRUE(bold(model, core.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(bold(model, declared_value(model, "${DEFS}")));
    stack_.undo();
    EXPECT_FALSE(bold(model, declared_value(model, "core")));
    EXPECT_EQ(cell(model, 0, VisibilityColumn, declared_value(model, "core").parent()), "PRIVATE");
}

TEST_F(EditableDetails, InReadOnlyModeNoCellIsEditable) {
    TargetDetailsModel model{session_, "app"};
    model.set_read_only(true);
    const auto core = declared_value(model, "core");
    EXPECT_FALSE(editable(model, core));
    EXPECT_FALSE(editable(model, core.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(model.setData(core.siblingAtColumn(VisibilityColumn), "PUBLIC"));
    EXPECT_FALSE(stack_.can_undo());
}

TEST_F(EditableDetails, AnExternalTargetHasNoEditableCell) {
    TargetDetailsModel model{session_, "ext"};
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_FALSE(model.setData(model.index(0, 0), "x"));
    EXPECT_FALSE(stack_.can_undo());
}
