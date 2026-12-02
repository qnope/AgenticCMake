#include <cstddef>
#include <string>
#include <utility>

#include <QModelIndex>
#include <QString>
#include <gtest/gtest.h>

#include "model/project.h"
#include "model/project_tree_model.h"

using namespace agentic_cmake::model;

namespace {

QString text(const ProjectTreeModel& model, const QModelIndex& index) {
    return model.data(index, Qt::DisplayRole).toString();
}

Target target(std::string name, std::size_t directory) {
    return Target{.name = std::move(name), .directory = directory};
}

ProjectTreeModel root_with_lib_and_targets() {
    return ProjectTreeModel{
        Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"b", "a"}},
                 Directory{.source_path = "lib", .parent = 0}},
                {target("b", 0), target("a", 0)}},
        "/dev/MyEngine"};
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

TEST(ProjectTreeModel, DirectoriesComeFirstThenTargetsSortedByName) {
    const auto model = root_with_lib_and_targets();
    const auto root = model.index(0, 0);
    ASSERT_EQ(model.rowCount(root), 3);
    EXPECT_EQ(text(model, model.index(0, 0, root)), "lib");
    EXPECT_EQ(text(model, model.index(1, 0, root)), "a");
    EXPECT_EQ(text(model, model.index(2, 0, root)), "b");
    EXPECT_EQ(model.parent(model.index(1, 0, root)), root);
}

TEST(ProjectTreeModel, NestedTargetsBelongToTheirDirectory) {
    const ProjectTreeModel model{
        Project{{Directory{.source_path = ".", .subdirectories = {1}},
                 Directory{.source_path = "core/render", .parent = 0, .targets = {"render"}}},
                {target("render", 1)}},
        "/dev/MyEngine"};
    const auto render_dir = model.index(0, 0, model.index(0, 0));
    ASSERT_EQ(model.rowCount(render_dir), 1);
    EXPECT_EQ(text(model, model.index(0, 0, render_dir)), "render");
    EXPECT_EQ(model.parent(model.index(0, 0, render_dir)), render_dir);
}

TEST(ProjectTreeModel, TargetNodeHasTargetKindAndItsName) {
    const auto model = root_with_lib_and_targets();
    const auto a = model.index(1, 0, model.index(0, 0));
    EXPECT_EQ(model.kind(a), NodeKind::Target);
    EXPECT_EQ(model.value(a), "a");
}

TEST(ProjectTreeModel, DirectoryNodeHasDirectoryKindAndItsSourcePath) {
    const auto model = root_with_lib_and_targets();
    const auto lib = model.index(0, 0, model.index(0, 0));
    EXPECT_EQ(model.kind(lib), NodeKind::Directory);
    EXPECT_EQ(model.value(lib), "lib");
    EXPECT_EQ(model.data(lib, ProjectTreeModel::ValueRole).toString(), "lib");
}

TEST(ProjectTreeModel, FindTargetGivesTheTargetNode) {
    const auto model = root_with_lib_and_targets();
    const auto found = model.find_target("a");
    ASSERT_TRUE(found.isValid());
    EXPECT_EQ(found, model.index(1, 0, model.index(0, 0)));
}

TEST(ProjectTreeModel, FindTargetGivesAnInvalidIndexForAnUnknownName) {
    EXPECT_FALSE(root_with_lib_and_targets().find_target("zz").isValid());
}

namespace {

ProjectTreeModel root_and_subdir_with_targets() {
    return ProjectTreeModel{
        Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"b", "a"}},
                 Directory{.source_path = "sub", .parent = 0, .targets = {"c"}}},
                {target("b", 0), target("a", 0), target("c", 1)}},
        "/dev/MyEngine"};
}

}  // namespace

TEST(ProjectTreeModel, ProjectFolderIsTheOnlyTopLevelRowAboveSubdirThenSortedTargets) {
    const auto model = root_and_subdir_with_targets();
    ASSERT_EQ(model.rowCount({}), 1);
    const auto root = model.index(0, 0);
    EXPECT_EQ(text(model, root), "MyEngine");
    ASSERT_EQ(model.rowCount(root), 3);
    const auto sub = model.index(0, 0, root);
    EXPECT_EQ(text(model, sub), "sub");
    EXPECT_EQ(text(model, model.index(1, 0, root)), "a");
    EXPECT_EQ(text(model, model.index(2, 0, root)), "b");
    ASSERT_EQ(model.rowCount(sub), 1);
    EXPECT_EQ(text(model, model.index(0, 0, sub)), "c");
}

TEST(ProjectTreeModel, ValueRoleOfATargetIsItsName) {
    const auto model = root_and_subdir_with_targets();
    const auto b = model.index(2, 0, model.index(0, 0));
    EXPECT_EQ(model.data(b, ProjectTreeModel::ValueRole).toString(), "b");
    EXPECT_EQ(model.kind(b), NodeKind::Target);
}

TEST(ProjectTreeModel, FindTargetGivesANestedTarget) {
    const auto model = root_and_subdir_with_targets();
    const auto sub = model.index(0, 0, model.index(0, 0));
    EXPECT_EQ(model.find_target("c"), model.index(0, 0, sub));
    EXPECT_FALSE(model.find_target("missing").isValid());
}

TEST(ProjectTreeModel, EmptyProjectHasNoRow) {
    const ProjectTreeModel model{Project{}, "/dev/MyEngine"};
    EXPECT_EQ(model.rowCount({}), 0);
}
