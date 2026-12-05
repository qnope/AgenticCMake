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
