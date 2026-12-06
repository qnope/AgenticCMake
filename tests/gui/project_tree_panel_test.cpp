#include <QFont>
#include <gtest/gtest.h>

#include "model/project.h"
#include "model/project_tree_model.h"

#include "gui/project_tree_panel.h"

using agentic_cmake::gui::icon_of;
using agentic_cmake::gui::ProjectTreeIcons;
using agentic_cmake::gui::target_index;
using agentic_cmake::gui::target_name;
using agentic_cmake::model::Directory;
using agentic_cmake::model::Project;
using agentic_cmake::model::ProjectTreeModel;
using agentic_cmake::model::Target;
using agentic_cmake::model::TargetType;
using agentic_cmake::model::NodeKind;

TEST(ProjectTreePanelTest, DirectoryAndTargetNodesHaveDifferentIcons) {
    EXPECT_EQ(icon_of(NodeKind::Directory), QStyle::SP_DirIcon);
    EXPECT_NE(icon_of(NodeKind::Target), icon_of(NodeKind::Directory));
}

TEST(ProjectTreePanelTest, TargetIndexFindsTheNodeOfATargetByItsName) {
    ProjectTreeModel tree{
        Project{{Directory{.source_path = ".", .targets = {"app", "lib"}}},
                {Target{.name = "app", .type = TargetType::Executable, .directory = 0},
                 Target{.name = "lib", .type = TargetType::StaticLibrary, .directory = 0}}},
        "root"};
    ProjectTreeIcons icons;
    icons.setSourceModel(&tree);

    const auto lib = target_index(icons, "lib");

    EXPECT_EQ(lib.data().toString(), "lib");
    EXPECT_EQ(target_name(lib), "lib");
    EXPECT_EQ(target_name(icons.index(0, 0)), "");
    EXPECT_FALSE(target_index(icons, "missing").isValid());
}

namespace {

using agentic_cmake::gui::TreeAction;
using agentic_cmake::gui::tree_menu_entries;

// `app` (editable) and `core` (not editable) in the top directory, the external target `zlib`; `app` is changed.
ProjectTreeModel editable_tree() {
    return ProjectTreeModel{
        Project{{Directory{.source_path = ".", .targets = {"app", "core", "zlib"}}},
                {Target{.name = "app", .type = TargetType::Executable, .directory = 0, .editable = true},
                 Target{.name = "core", .type = TargetType::StaticLibrary, .directory = 0},
                 Target{.name = "zlib", .directory = 0, .external = true}}},
        "root", {"app"}};
}

}  // namespace

TEST(ProjectTreePanelTest, ChangedTargetIsShownInBold) {
    auto tree = editable_tree();
    ProjectTreeIcons icons;
    icons.setSourceModel(&tree);

    EXPECT_TRUE(target_index(icons, "app").data(Qt::FontRole).value<QFont>().bold());
    EXPECT_FALSE(target_index(icons, "core").data(Qt::FontRole).value<QFont>().bold());
}

TEST(ProjectTreeMenu, DirectoryOffersNewTarget) {
    auto tree = editable_tree();
    ProjectTreeIcons icons;
    icons.setSourceModel(&tree);

    const auto entries = tree_menu_entries(icons.index(0, 0), false);

    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].action, TreeAction::NewTarget);
    EXPECT_EQ(entries[0].text, QString("New target…"));
    EXPECT_TRUE(entries[0].enabled);
}

TEST(ProjectTreeMenu, TargetOffersDeleteTarget) {
    auto tree = editable_tree();
    ProjectTreeIcons icons;
    icons.setSourceModel(&tree);

    const auto entries = tree_menu_entries(target_index(icons, "app"), false);

    ASSERT_EQ(entries.size(), 1u);
    EXPECT_EQ(entries[0].action, TreeAction::DeleteTarget);
    EXPECT_EQ(entries[0].text, QString("Delete target"));
    EXPECT_TRUE(entries[0].enabled);
}

TEST(ProjectTreeMenu, TargetThatIsNotEditableOrExternalCannotBeDeleted) {
    auto tree = editable_tree();
    ProjectTreeIcons icons;
    icons.setSourceModel(&tree);

    EXPECT_FALSE(tree_menu_entries(target_index(icons, "core"), false).at(0).enabled);
    EXPECT_FALSE(tree_menu_entries(target_index(icons, "zlib"), false).at(0).enabled);
    EXPECT_FALSE(tree_menu_entries(target_index(icons, "zlib").parent(), false).at(0).enabled);
}

TEST(ProjectTreeMenu, ReadOnlyDisablesEveryEntry) {
    auto tree = editable_tree();
    ProjectTreeIcons icons;
    icons.setSourceModel(&tree);

    EXPECT_FALSE(tree_menu_entries(icons.index(0, 0), true).at(0).enabled);
    EXPECT_FALSE(tree_menu_entries(target_index(icons, "app"), true).at(0).enabled);
}

TEST(ProjectTreeMenu, NoNodeHasNoEntry) { EXPECT_TRUE(tree_menu_entries({}, false).empty()); }

TEST(ProjectTreePanelTest, TargetMovedToAnotherFolderStaysTheCurrentNodeUnderItsNewFolder) {
    using agentic_cmake::gui::kept_node;
    ProjectTreeModel moved{
        Project{{Directory{.source_path = ".", .subdirectories = {1, 2}},
                 Directory{.source_path = "libs/core", .parent = 0},
                 Directory{.source_path = "app", .parent = 0, .targets = {"core"}}},
                {Target{.name = "core", .type = TargetType::StaticLibrary, .directory = 2, .editable = true}}},
        "root", {"core"}};
    ProjectTreeIcons icons;
    icons.setSourceModel(&moved);

    const auto current = kept_node(icons, "core", "libs/core");

    EXPECT_EQ(target_name(current), "core");
    EXPECT_EQ(current.parent().data(ProjectTreeModel::ValueRole).toString(), "app");
}
