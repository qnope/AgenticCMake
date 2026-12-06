#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <QModelIndex>
#include <QStringList>
#include <QVariant>
#include <gtest/gtest.h>

#include "model/project.h"
#include "model/target_details_model.h"
#include "tool/edit_commands.h"
#include "tool/project_edits.h"
#include "target_details_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using namespace agentic_cmake::tool::target_details_test;

namespace {

bool editable(const TargetDetailsModel& model, const QModelIndex& index) {
    return model.flags(index).testFlag(Qt::ItemIsEditable);
}

Visibility pending_visibility(const EditSession& session, std::string_view target, std::size_t link) {
    return session.pending().project.find_target(target)->declared.links.at(link).visibility;
}

}  // namespace

TEST_F(EditableDetails, ValueAndVisibilityOfAnUnlockedValueAreEditable) {
    auto& model = details("app");
    const auto core = declared_value(model, "core");
    EXPECT_TRUE(editable(model, core));
    EXPECT_TRUE(editable(model, core.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(editable(model, model.index(0, 0)));
    EXPECT_FALSE(editable(model, core.parent()));
    const auto effective_core = model.index(0, 0, model.index(0, 0, model.index(1, 0)));
    EXPECT_FALSE(editable(model, effective_core));
}

TEST_F(EditableDetails, SettingTheVisibilityPushesTheEdit) {
    auto& model = details("app");
    EXPECT_TRUE(model.setData(declared_value(model, "core").siblingAtColumn(VisibilityColumn), "PUBLIC"));
    EXPECT_TRUE(stack_.can_undo());
    EXPECT_EQ(pending_visibility(session_, "app", 0), Visibility::Public);
    EXPECT_EQ(cell(model, 0, VisibilityColumn, declared_value(model, "core").parent()), "PUBLIC");
}

TEST_F(EditableDetails, SettingTheValuePushesTheEdit) {
    auto& model = details("app");
    EXPECT_TRUE(model.setData(declared_value(model, "core"), "base"));
    EXPECT_TRUE(stack_.can_undo());
    EXPECT_EQ(session_.pending().project.find_target("app")->declared.links.at(0).value, "base");
    EXPECT_TRUE(declared_value(model, "base").isValid());
}

TEST_F(EditableDetails, SettingTheSameValueOrVisibilityPushesNothing) {
    auto& model = details("app");
    const auto core = declared_value(model, "core");
    EXPECT_TRUE(model.setData(core, "core"));
    EXPECT_TRUE(model.setData(core.siblingAtColumn(VisibilityColumn), "PRIVATE"));
    EXPECT_FALSE(stack_.can_undo());
}

TEST_F(EditableDetails, VisibilityAcceptsOnlyTheThreeKeywords) {
    auto& model = details("app");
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
    auto& model = details("iface");
    const auto visibility = declared_value(model, "inc").siblingAtColumn(VisibilityColumn);
    EXPECT_EQ(model.data(visibility, TargetDetailsModel::ChoicesRole).toStringList(), (QStringList{"INTERFACE"}));
    EXPECT_FALSE(model.setData(visibility, "PUBLIC"));
    EXPECT_FALSE(stack_.can_undo());
}

TEST_F(EditableDetails, ALockedValueIsNotEditableAndItsTooltipSaysWhy) {
    auto& model = details("app");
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
    auto& model = details("app");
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
    auto& model = details("app");
    model.set_read_only(true);
    const auto core = declared_value(model, "core");
    EXPECT_FALSE(editable(model, core));
    EXPECT_FALSE(editable(model, core.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(model.setData(core.siblingAtColumn(VisibilityColumn), "PUBLIC"));
    EXPECT_FALSE(stack_.can_undo());
}

TEST_F(EditableDetails, AnExternalTargetHasNoEditableCell) {
    auto& model = details("ext");
    EXPECT_EQ(model.rowCount(), 0);
    EXPECT_FALSE(model.setData(model.index(0, 0), "x"));
    EXPECT_FALSE(stack_.can_undo());
}

namespace {

// The edits that a model forwards to its callback, with their texts.
struct ForwardedEdits {
    TargetDetailsModel::EditFunction function(bool accept = true) {
        return [this, accept](const std::string& text, const ValueEdit& edit) {
            texts.push_back(text);
            edits.push_back(edit);
            return accept;
        };
    }

    std::vector<std::string> texts;
    std::vector<ValueEdit> edits;
};

}  // namespace

TEST(DetailsOnAPendingProject, AValueEditIsForwardedWithItsTextAndChangesNoRow) {
    const auto pending = sample_pending();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "app", forwarded.function()};
    EXPECT_TRUE(model.setData(declared_value(model, "core"), "base"));
    ASSERT_EQ(forwarded.edits.size(), 1U);
    EXPECT_EQ(forwarded.texts, std::vector<std::string>{"Change value"});
    const auto edited = apply_value_edit(pending, forwarded.edits[0]);
    ASSERT_TRUE(edited.has_value());
    EXPECT_EQ(edited->project.find_target("app")->declared.links.at(0).value, "base");
    EXPECT_TRUE(declared_value(model, "core").isValid());
    EXPECT_FALSE(declared_value(model, "base").isValid());
}

TEST(DetailsOnAPendingProject, AVisibilityEditIsForwardedWithItsTextAndChangesNoRow) {
    const auto pending = sample_pending();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "app", forwarded.function()};
    const auto visibility = declared_value(model, "core").siblingAtColumn(VisibilityColumn);
    EXPECT_TRUE(model.setData(visibility, "PUBLIC"));
    ASSERT_EQ(forwarded.edits.size(), 1U);
    EXPECT_EQ(forwarded.texts, std::vector<std::string>{"Change visibility"});
    EXPECT_EQ(forwarded.edits[0], (ValueEdit{.target = "app", .category = SettingCategory::Links, .index = 0,
                                             .change = Visibility::Public}));
    const auto edited = apply_value_edit(pending, forwarded.edits[0]);
    ASSERT_TRUE(edited.has_value());
    EXPECT_EQ(edited->project.find_target("app")->declared.links.at(0).visibility, Visibility::Public);
    EXPECT_EQ(visibility.data().toString(), "PRIVATE");
}

TEST(DetailsOnAPendingProject, ARefusedEditIsNotSet) {
    const auto pending = sample_pending();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "app", forwarded.function(false)};
    EXPECT_FALSE(model.setData(declared_value(model, "core"), "base"));
    EXPECT_EQ(forwarded.edits.size(), 1U);
}

TEST(DetailsOnAPendingProject, ShowsTheNewPendingProjectItIsGiven) {
    const auto pending = sample_pending();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "app", forwarded.function()};
    ASSERT_TRUE(model.setData(declared_value(model, "core"), "base"));
    const auto edited = apply_value_edit(pending, forwarded.edits[0]);
    ASSERT_TRUE(edited.has_value());
    model.set_pending(*edited, pending.project);
    const auto base = declared_value(model, "base");
    ASSERT_TRUE(base.isValid());
    EXPECT_TRUE(bold(model, base));
    EXPECT_FALSE(declared_value(model, "core").isValid());
}

TEST(DetailsOnAPendingProject, BuiltOnAProjectAloneNoCellIsEditable) {
    const auto pending = sample_pending();
    TargetDetailsModel model{pending.project, "app"};
    const auto core = declared_value(model, "core");
    ASSERT_TRUE(core.isValid());
    EXPECT_FALSE(editable(model, core));
    EXPECT_FALSE(editable(model, core.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(model.setData(core, "base"));
}

namespace {

SettingValue alias(std::string name, CallLock lock = CallLock::None) {
    return {.value = std::move(name), .call = {.file = "CMakeLists.txt", .line = 4, .lock = lock}};
}

// `core` is an editable library with the aliases `Demo::core` (unlocked) and `Old::core` (under an if()).
PendingProject pending_with_aliases(std::vector<SettingValue> aliases = {alias("Demo::core"),
                                                                         alias("Old::core", CallLock::Block)}) {
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .editable = true};
    core.declared.aliases = std::move(aliases);
    return {.project = Project{{Directory{.source_path = ".", .targets = {"core"}}}, {core}}};
}

}  // namespace

TEST(DetailsOfAliases, TheValueOfAnUnlockedAliasIsEditableItsVisibilityIsEmptyAndNot) {
    const auto pending = pending_with_aliases();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "core", forwarded.function()};
    const auto demo = declared_value(model, "Demo::core");
    ASSERT_TRUE(demo.isValid());
    EXPECT_EQ(cell(model, 0, ValueColumn, model.index(0, 0)), "Aliases");
    EXPECT_TRUE(editable(model, demo));
    const auto visibility = demo.siblingAtColumn(VisibilityColumn);
    EXPECT_TRUE(visibility.data().toString().isEmpty());
    EXPECT_FALSE(editable(model, visibility));
    EXPECT_FALSE(model.data(visibility, TargetDetailsModel::ChoicesRole).isValid());
    EXPECT_FALSE(model.setData(visibility, "PUBLIC"));
    EXPECT_TRUE(forwarded.edits.empty());
}

TEST(DetailsOfAliases, ALockedAliasIsNotEditableAndItsTooltipSaysWhy) {
    const auto pending = pending_with_aliases();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "core", forwarded.function()};
    const auto old = declared_value(model, "Old::core");
    ASSERT_TRUE(old.isValid());
    EXPECT_FALSE(editable(model, old));
    EXPECT_FALSE(model.setData(old, "New::core"));
    EXPECT_TRUE(forwarded.edits.empty());
    EXPECT_EQ(model.data(old, Qt::ToolTipRole).toString(), "Written under a condition or in a function");
    EXPECT_FALSE(model.data(declared_value(model, "Demo::core"), Qt::ToolTipRole).isValid());
}

TEST(DetailsOfAliases, APendingAliasIsBold) {
    const auto loaded = pending_with_aliases();
    auto pending = pending_with_aliases({alias("Demo::core"), alias("Old::core", CallLock::Block), alias("New::core")});
    pending.changed_targets.insert("core");
    ForwardedEdits forwarded;
    const TargetDetailsModel model{pending, loaded.project, "core", forwarded.function()};
    EXPECT_TRUE(bold(model, declared_value(model, "New::core")));
    EXPECT_FALSE(bold(model, declared_value(model, "Demo::core")));
}

TEST(DetailsOfAliases, InReadOnlyModeNoAliasCellIsEditable) {
    const auto pending = pending_with_aliases();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "core", forwarded.function()};
    model.set_read_only(true);
    const auto demo = declared_value(model, "Demo::core");
    ASSERT_TRUE(demo.isValid());
    EXPECT_FALSE(editable(model, demo));
    EXPECT_FALSE(editable(model, demo.siblingAtColumn(VisibilityColumn)));
    EXPECT_FALSE(model.setData(demo, "New::core"));
    EXPECT_TRUE(forwarded.edits.empty());
}

TEST(DetailsOfAliases, EditingTheValueCallsTheEditFunctionWithTheCategoryAliases) {
    const auto pending = pending_with_aliases();
    ForwardedEdits forwarded;
    TargetDetailsModel model{pending, pending.project, "core", forwarded.function()};
    EXPECT_TRUE(model.setData(declared_value(model, "Demo::core"), "New::core"));
    EXPECT_EQ(forwarded.texts, std::vector<std::string>{"Change value"});
    ASSERT_EQ(forwarded.edits.size(), 1U);
    EXPECT_EQ(forwarded.edits[0], (ValueEdit{.target = "core", .category = SettingCategory::Aliases, .index = 0,
                                             .change = std::string{"New::core"}}));
}

// T12 A1 and B11: the cell editor of an alias opens with its name in it.
TEST(DetailsOfAliases, TheEditTextOfAnAliasIsItsName) {
    const auto pending = pending_with_aliases();
    ForwardedEdits forwarded;
    const TargetDetailsModel model{pending, pending.project, "core", forwarded.function()};
    EXPECT_EQ(model.data(declared_value(model, "Demo::core"), Qt::EditRole).toString(), "Demo::core");
}

TEST_F(EditableDetails, TheEditTextOfAValueIsTheValue) {
    const auto& model = details("app");
    EXPECT_EQ(model.data(declared_value(model, "core"), Qt::EditRole).toString(), "core");
}
