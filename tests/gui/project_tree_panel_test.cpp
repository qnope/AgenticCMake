#include <gtest/gtest.h>

#include <QAbstractItemModel>
#include <QApplication>
#include <QIcon>
#include <QImage>
#include <QPixmap>
#include <QItemSelectionModel>
#include <QTreeView>

#include <string>
#include <vector>

#include "test_application.h"

import agentic_cmake.model.project;
import agentic_cmake.gui.project_tree_panel;

using namespace agentic_cmake::model;
using agentic_cmake::gui::ProjectTreePanel;

namespace {

Project project() {
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                    Directory{.source_path = "libs/math", .parent = 0, .targets = {"math"}}},
                   {Target{.name = "app", .directory = 0}, Target{.name = "math", .directory = 1}}};
}

struct Recorder {
    std::vector<std::string> targets;
    std::vector<std::string> directories;
};

class ProjectTreePanelTest : public ::testing::Test {
protected:
    void SetUp() override {
        panel.show_project(project(), "/dev/MyEngine");
        panel.on_target_selected([this](const std::string& name) { recorder.targets.push_back(name); });
        panel.on_directory_selected([this](const std::string& path) { recorder.directories.push_back(path); });
    }

    void click(const QModelIndex& index) {
        tree().selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    }

    QTreeView& tree() { return *panel.findChild<QTreeView*>(); }

    QApplication& application = test_application();
    ProjectTreePanel panel;
    Recorder recorder;
};

}  // namespace

TEST_F(ProjectTreePanelTest, SelectingATargetNodeEmitsItsName) {
    const auto root = tree().model()->index(0, 0);
    click(tree().model()->index(1, 0, root));
    EXPECT_EQ(recorder.targets, std::vector<std::string>{"app"});
    EXPECT_TRUE(recorder.directories.empty());
}

TEST_F(ProjectTreePanelTest, SelectingADirectoryNodeEmitsItsPath) {
    const auto root = tree().model()->index(0, 0);
    click(tree().model()->index(0, 0, root));
    EXPECT_EQ(recorder.directories, std::vector<std::string>{"libs/math"});
    EXPECT_TRUE(recorder.targets.empty());
}

TEST_F(ProjectTreePanelTest, SelectTargetSelectsTheNodeWithoutEmitting) {
    panel.select_target("math");
    const auto current = tree().currentIndex();
    EXPECT_EQ(current.data().toString(), "math");
    EXPECT_EQ(current.parent().data().toString(), "math");
    EXPECT_TRUE(recorder.targets.empty());
    EXPECT_TRUE(recorder.directories.empty());
}

TEST_F(ProjectTreePanelTest, DirectoryAndTargetNodesHaveDifferentIcons) {
    const auto& model = *tree().model();
    const auto root = model.index(0, 0);
    const auto icon = [&](const QModelIndex& index) { return model.data(index, Qt::DecorationRole).value<QIcon>(); };
    const auto directory = icon(model.index(0, 0, root));
    const auto target = icon(model.index(1, 0, root));
    ASSERT_FALSE(directory.isNull());
    ASSERT_FALSE(target.isNull());
    EXPECT_NE(directory.pixmap(16).toImage(), target.pixmap(16).toImage());
    EXPECT_EQ(icon(root).pixmap(16).toImage(), directory.pixmap(16).toImage());
}
