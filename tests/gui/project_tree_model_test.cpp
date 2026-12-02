#include <gtest/gtest.h>

#include <QModelIndex>
#include <QString>

#include <QIcon>

#include <optional>

#include "test_application.h"

import agentic_cmake.model.project;
import agentic_cmake.gui.project_tree_model;

using namespace agentic_cmake::model;
using agentic_cmake::gui::NodeKind;
using agentic_cmake::gui::ProjectTreeModel;

namespace {

QString text(const ProjectTreeModel& model, const QModelIndex& index) {
    return model.data(index, Qt::DisplayRole).toString();
}

Target target(std::string name, std::size_t directory) {
    return Target{.name = std::move(name), .directory = directory};
}

}  // namespace

TEST(ProjectTreeModel, RootIsNamedAfterTheSourceFolder) {
    const ProjectTreeModel model{Project{{Directory{.source_path = "."}}, {}}, "/home/me/dev/MyEngine"};
    ASSERT_EQ(model.rowCount(), 1);
    EXPECT_EQ(text(model, model.index(0, 0)), "MyEngine");
}

TEST(ProjectTreeModel, SubdirectoryIsNamedAfterItsDirectory) {
    const ProjectTreeModel model{
        Project{{Directory{.source_path = ".", .subdirectories = {1}},
                 Directory{.source_path = "libs/math", .parent = 0}},
                {}},
        "/dev/MyEngine"};
    const auto root = model.index(0, 0);
    ASSERT_EQ(model.rowCount(root), 1);
    EXPECT_EQ(text(model, model.index(0, 0, root)), "math");
}

TEST(ProjectTreeModel, SubdirectoriesKeepTheModelOrder) {
    const ProjectTreeModel model{
        Project{{Directory{.source_path = ".", .subdirectories = {1, 2}},
                 Directory{.source_path = "zeta", .parent = 0},
                 Directory{.source_path = "alpha", .parent = 0}},
                {}},
        "/dev/MyEngine"};
    const auto root = model.index(0, 0);
    ASSERT_EQ(model.rowCount(root), 2);
    EXPECT_EQ(text(model, model.index(0, 0, root)), "zeta");
    EXPECT_EQ(text(model, model.index(1, 0, root)), "alpha");
}

TEST(ProjectTreeModel, TargetsComeAfterSubdirectoriesSortedByName) {
    const ProjectTreeModel model{
        Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"b_lib", "a_app"}},
                 Directory{.source_path = "core/render", .parent = 0, .targets = {"render"}}},
                {target("b_lib", 0), target("a_app", 0), target("render", 1)}},
        "/dev/MyEngine"};
    const auto root = model.index(0, 0);
    ASSERT_EQ(model.rowCount(root), 3);
    EXPECT_EQ(text(model, model.index(0, 0, root)), "render");
    EXPECT_EQ(text(model, model.index(1, 0, root)), "a_app");
    EXPECT_EQ(text(model, model.index(2, 0, root)), "b_lib");
    const auto render_dir = model.index(0, 0, root);
    ASSERT_EQ(model.rowCount(render_dir), 1);
    EXPECT_EQ(text(model, model.index(0, 0, render_dir)), "render");
    EXPECT_EQ(model.parent(model.index(0, 0, render_dir)), render_dir);
    EXPECT_EQ(model.parent(render_dir), root);
}

TEST(ProjectTreeModel, DirectoryAndTargetNodesAreDistinguishable) {
    const ProjectTreeModel model{
        Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                 Directory{.source_path = "lib", .parent = 0}},
                {target("app", 0)}},
        "/dev/MyEngine"};
    const auto root = model.index(0, 0);
    EXPECT_EQ(model.kind(root), NodeKind::Directory);
    EXPECT_EQ(model.kind(model.index(0, 0, root)), NodeKind::Directory);
    EXPECT_EQ(model.kind(model.index(1, 0, root)), NodeKind::Target);
    test_application();
    const auto icon = [&](const QModelIndex& index) { return model.data(index, Qt::DecorationRole).value<QIcon>(); };
    EXPECT_FALSE(icon(root).isNull());
    EXPECT_NE(icon(root).cacheKey(), icon(model.index(1, 0, root)).cacheKey());
}
