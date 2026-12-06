#include <gtest/gtest.h>

#include "model/project.h"
#include "model/project_tree_model.h"

#include "gui/project_tree_panel.h"
#include "gui/tree_drop.h"

using agentic_cmake::gui::can_drag;
using agentic_cmake::gui::can_drop;
using agentic_cmake::gui::drop_request;
using agentic_cmake::gui::ProjectTreeIcons;
using agentic_cmake::gui::target_index;
using agentic_cmake::gui::TreeAction;
using agentic_cmake::model::Directory;
using agentic_cmake::model::Project;
using agentic_cmake::model::ProjectTreeModel;
using agentic_cmake::model::SettingValue;
using agentic_cmake::model::Target;
using agentic_cmake::model::TargetType;

namespace {

// The folders `.`, `libs`, `libs/core`, `libs/foo`, `libs/foo/tests` and `app`; the editable target `core` of
// `libs/core` with its alias `Demo::core`, and the external target `zlib`.
Project drag_project() {
    Target core{.name = "core", .type = TargetType::StaticLibrary, .directory = 2, .editable = true};
    core.declared.aliases = {SettingValue{.value = "Demo::core"}};
    return Project{{Directory{.source_path = ".", .subdirectories = {1, 5}, .targets = {"zlib"}},
                    Directory{.source_path = "libs", .parent = 0, .subdirectories = {2, 3}},
                    Directory{.source_path = "libs/core", .parent = 1, .targets = {"core"}},
                    Directory{.source_path = "libs/foo", .parent = 1, .subdirectories = {4}},
                    Directory{.source_path = "libs/foo/tests", .parent = 3},
                    Directory{.source_path = "app", .parent = 0}},
                   {core, Target{.name = "zlib", .directory = 0, .external = true}}};
}

// The tree of `drag_project`, with the node of each folder and target the tests drag and drop.
class TreeDrop : public ::testing::Test {
protected:
    TreeDrop() { icons_.setSourceModel(&tree_); }

    QModelIndex top() const { return icons_.index(0, 0); }
    QModelIndex libs() const { return icons_.index(0, 0, top()); }
    QModelIndex app() const { return icons_.index(1, 0, top()); }
    QModelIndex external_folder() const { return icons_.index(2, 0, top()); }
    QModelIndex foo() const { return icons_.index(1, 0, libs()); }
    QModelIndex foo_tests() const { return icons_.index(0, 0, foo()); }
    QModelIndex core() const { return target_index(icons_, "core"); }
    QModelIndex alias() const { return icons_.index(0, 0, core()); }
    QModelIndex zlib() const { return target_index(icons_, "zlib"); }

private:
    ProjectTreeModel tree_{drag_project(), "root"};
    ProjectTreeIcons icons_;
};

}  // namespace

TEST_F(TreeDrop, EditableTargetCanBeDragged) { EXPECT_TRUE(can_drag(core(), false)); }

TEST_F(TreeDrop, EditableFolderCanBeDraggedButNotTheTopLevelFolder) {
    EXPECT_TRUE(can_drag(foo(), false));
    EXPECT_FALSE(can_drag(top(), false));
}

TEST_F(TreeDrop, AliasAndExternalNodesCannotBeDragged) {
    EXPECT_FALSE(can_drag(alias(), false));
    EXPECT_FALSE(can_drag(zlib(), false));
    EXPECT_FALSE(can_drag(external_folder(), false));
}

TEST_F(TreeDrop, NoNodeOfAReadOnlyProjectCanBeDragged) {
    EXPECT_FALSE(can_drag(core(), true));
    EXPECT_FALSE(can_drag(foo(), true));
}

TEST_F(TreeDrop, TargetOverAnEditableFolderIsAccepted) {
    EXPECT_TRUE(can_drop(core(), app()));
    EXPECT_TRUE(can_drop(core(), top()));
}

TEST_F(TreeDrop, FolderOverItselfOrOneOfItsSubfoldersIsRefused) {
    EXPECT_FALSE(can_drop(foo(), foo()));
    EXPECT_FALSE(can_drop(foo(), foo_tests()));
    EXPECT_TRUE(can_drop(foo(), app()));
}

TEST_F(TreeDrop, DragOverATargetAnAliasOrAnExternalNodeIsRefused) {
    EXPECT_FALSE(can_drop(foo(), core()));
    EXPECT_FALSE(can_drop(foo(), alias()));
    EXPECT_FALSE(can_drop(core(), zlib()));
    EXPECT_FALSE(can_drop(core(), external_folder()));
}

TEST_F(TreeDrop, TargetDroppedOnAFolderAsksToMoveTheTarget) {
    const auto request = drop_request(core(), app());

    ASSERT_TRUE(request);
    EXPECT_EQ(request->action, TreeAction::MoveTarget);
    EXPECT_EQ(request->value, "core");
    EXPECT_EQ(request->destination, "app");
}

TEST_F(TreeDrop, FolderDroppedOnAFolderAsksToMoveTheFolder) {
    const auto request = drop_request(foo(), app());

    ASSERT_TRUE(request);
    EXPECT_EQ(request->action, TreeAction::MoveFolder);
    EXPECT_EQ(request->value, "libs/foo");
    EXPECT_EQ(request->destination, "app");
}

TEST_F(TreeDrop, RefusedDropAsksNothing) { EXPECT_FALSE(drop_request(foo(), foo_tests())); }
