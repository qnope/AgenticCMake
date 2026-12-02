#include <gtest/gtest.h>

#include "model/project_tree_model.h"

#include "gui/project_tree_panel.h"

using agentic_cmake::gui::icon_of;
using agentic_cmake::model::NodeKind;

TEST(ProjectTreePanelTest, DirectoryAndTargetNodesHaveDifferentIcons) {
    EXPECT_EQ(icon_of(NodeKind::Directory), QStyle::SP_DirIcon);
    EXPECT_NE(icon_of(NodeKind::Target), icon_of(NodeKind::Directory));
}
