#include <gtest/gtest.h>

import agentic_cmake.qt.widgets;

import agentic_cmake.model.project_tree_model;
import agentic_cmake.gui.project_tree_panel;

using agentic_cmake::gui::icon_of;
using agentic_cmake::model::NodeKind;

TEST(ProjectTreePanelTest, DirectoryAndTargetNodesHaveDifferentIcons) {
    EXPECT_EQ(icon_of(NodeKind::Directory), QStyle::SP_DirIcon);
    EXPECT_NE(icon_of(NodeKind::Target), icon_of(NodeKind::Directory));
}
