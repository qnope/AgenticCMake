#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include <QModelIndex>
#include <QString>
#include <gtest/gtest.h>

#include "cmake/block_condition.h"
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

namespace {

Target external_target(std::string name, std::size_t directory) {
    return Target{.name = std::move(name), .directory = directory, .external = true};
}

ProjectTreeModel project_with_external_targets() {
    return ProjectTreeModel{
        Project{{Directory{.source_path = ".", .targets = {"app", "zlib", "Threads::Threads"}}},
                {target("app", 0), external_target("zlib", 0), external_target("Threads::Threads", 0)}},
        "/dev/MyEngine"};
}

}  // namespace

TEST(ProjectTreeModel, ExternalTargetsAreInALastFolderSortedByName) {
    const auto model = project_with_external_targets();
    const auto root = model.index(0, 0);
    ASSERT_EQ(model.rowCount(root), 2);
    EXPECT_EQ(text(model, model.index(0, 0, root)), "app");
    const auto external = model.index(1, 0, root);
    EXPECT_EQ(text(model, external), "External dependencies");
    EXPECT_EQ(model.kind(external), NodeKind::Directory);
    ASSERT_EQ(model.rowCount(external), 2);
    EXPECT_EQ(text(model, model.index(0, 0, external)), "Threads::Threads");
    EXPECT_EQ(text(model, model.index(1, 0, external)), "zlib");
    EXPECT_EQ(model.kind(model.index(0, 0, external)), NodeKind::Target);
}

TEST(ProjectTreeModel, ExternalSubdirectoryIsHiddenAndItsTargetIsInTheExternalFolder) {
    const ProjectTreeModel model{
        Project{{Directory{.source_path = ".", .subdirectories = {1, 2}, .targets = {"app"}},
                 Directory{.source_path = "lib", .parent = 0},
                 Directory{.source_path = "build/_deps/gtest-src", .parent = 0, .targets = {"gtest"},
                           .external = true}},
                {target("app", 0), external_target("gtest", 2)}},
        "/dev/MyEngine"};
    const auto root = model.index(0, 0);
    ASSERT_EQ(model.rowCount(root), 3);
    EXPECT_EQ(text(model, model.index(0, 0, root)), "lib");
    EXPECT_EQ(text(model, model.index(1, 0, root)), "app");
    const auto external = model.index(2, 0, root);
    EXPECT_EQ(text(model, external), "External dependencies");
    ASSERT_EQ(model.rowCount(external), 1);
    EXPECT_EQ(text(model, model.index(0, 0, external)), "gtest");
}

TEST(ProjectTreeModel, NoExternalFolderWithoutExternalTarget) {
    const auto model = root_and_subdir_with_targets();
    const auto root = model.index(0, 0);
    for (int row = 0; row < model.rowCount(root); ++row) {
        EXPECT_NE(text(model, model.index(row, 0, root)), "External dependencies");
    }
}

TEST(ProjectTreeModel, FindTargetGivesAnExternalTargetInTheExternalFolder) {
    const auto model = project_with_external_targets();
    const auto external = model.index(1, 0, model.index(0, 0));
    EXPECT_EQ(model.find_target("zlib"), model.index(1, 0, external));
}

namespace {

ProjectTreeModel app_conditional_core_not() {
    auto app = target("app", 0);
    app.conditional = true;
    return ProjectTreeModel{
        Project{{Directory{.source_path = ".", .targets = {"app", "core"}}}, {app, target("core", 0)}},
        "/dev/MyEngine"};
}

}  // namespace

TEST(ProjectTreeModel, ConditionalTargetHasTheConditionalToolTip) {
    const auto model = app_conditional_core_not();
    EXPECT_EQ(model.data(model.find_target("app"), Qt::ToolTipRole).toString(),
              "Conditional: defined under a condition that cannot be decided without cmake");
}

TEST(ProjectTreeModel, TargetThatIsNotConditionalHasNoToolTip) {
    const auto model = app_conditional_core_not();
    EXPECT_FALSE(model.data(model.find_target("core"), Qt::ToolTipRole).isValid());
    EXPECT_FALSE(model.data(model.index(0, 0), Qt::ToolTipRole).isValid());
}

namespace {

Target editable_target(std::string name, std::size_t directory) {
    return Target{.name = std::move(name), .directory = directory, .editable = true};
}

// `app` (editable) and `core` (not editable) in the top directory, `lib` (editable) in `lib`, and the external
// target `zlib`.
Project pending_project() {
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app", "core", "zlib"}},
                    Directory{.source_path = "lib", .parent = 0, .targets = {"lib"}}},
                   {editable_target("app", 0), target("core", 0), editable_target("lib", 1),
                    external_target("zlib", 0)}};
}

}  // namespace

TEST(ProjectTreeModel, ChangedTargetsAreBold) {
    const ProjectTreeModel model{pending_project(), "/dev/MyEngine", {"lib"}};
    EXPECT_TRUE(model.data(model.find_target("lib"), Qt::FontRole).toBool());
    EXPECT_FALSE(model.data(model.find_target("app"), Qt::FontRole).toBool());
    EXPECT_FALSE(model.data(model.index(0, 0), Qt::FontRole).toBool());
}

TEST(ProjectTreeModel, NoTargetIsBoldWithoutChangedTargets) {
    const ProjectTreeModel model{pending_project(), "/dev/MyEngine"};
    EXPECT_FALSE(model.data(model.find_target("lib"), Qt::FontRole).toBool());
}

TEST(ProjectTreeModel, ProjectDirectoriesAndEditableTargetsAreEditable) {
    const ProjectTreeModel model{pending_project(), "/dev/MyEngine"};
    const auto root = model.index(0, 0);
    EXPECT_TRUE(model.data(root, ProjectTreeModel::EditableRole).toBool());
    EXPECT_TRUE(model.data(model.index(0, 0, root), ProjectTreeModel::EditableRole).toBool());
    EXPECT_TRUE(model.data(model.find_target("app"), ProjectTreeModel::EditableRole).toBool());
    EXPECT_FALSE(model.data(model.find_target("core"), ProjectTreeModel::EditableRole).toBool());
}

TEST(ProjectTreeModel, ExternalFolderAndExternalTargetsAreNotEditable) {
    const ProjectTreeModel model{pending_project(), "/dev/MyEngine"};
    const auto external = model.parent(model.find_target("zlib"));
    EXPECT_EQ(text(model, external), "External dependencies");
    EXPECT_FALSE(model.data(external, ProjectTreeModel::EditableRole).toBool());
    EXPECT_FALSE(model.data(model.find_target("zlib"), ProjectTreeModel::EditableRole).toBool());
}

namespace {

// The top directory with the subdirectories `tests` (condition `ENABLE_TESTS`) and `lib` (no condition).
Project project_with_conditional_tests() {
    return Project{{Directory{.source_path = ".", .subdirectories = {1, 2}},
                    Directory{.source_path = "tests",
                              .parent = 0,
                              .condition = agentic_cmake::cmake::BlockCondition{
                                  .option = agentic_cmake::cmake::OptionTerm{.name = "ENABLE_TESTS"}}},
                    Directory{.source_path = "lib", .parent = 0}},
                   {}};
}

Project project_with_aliases() {
    auto core = target("core", 0);
    core.declared.aliases = {SettingValue{.value = "Demo::core"}, SettingValue{.value = "Other::core"}};
    return Project{{Directory{.source_path = ".", .targets = {"core", "app"}}},
                   {core, target("app", 0)},
                   {{"Demo::core", "core"}, {"Other::core", "core"}},
                   "Demo"};
}

}  // namespace

TEST(ProjectTreeModel, DirectoryWithAConditionShowsItAfterItsName) {
    const ProjectTreeModel model{project_with_conditional_tests(), "/dev/MyEngine"};
    const auto root = model.index(0, 0);
    EXPECT_EQ(text(model, model.index(0, 0, root)), "tests [ENABLE_TESTS]");
    EXPECT_EQ(model.value(model.index(0, 0, root)), "tests");
    EXPECT_EQ(text(model, model.index(1, 0, root)), "lib");
}

TEST(ProjectTreeModel, DirectoryWhoseConditionIsAPendingChangeIsBold) {
    const ProjectTreeModel model{project_with_conditional_tests(), "/dev/MyEngine", {}, {"tests"}};
    const auto root = model.index(0, 0);
    EXPECT_TRUE(model.data(model.index(0, 0, root), Qt::FontRole).toBool());
    EXPECT_FALSE(model.data(model.index(1, 0, root), Qt::FontRole).toBool());
    EXPECT_FALSE(model.data(root, Qt::FontRole).toBool());
}

TEST(ProjectTreeModel, TargetWithTwoAliasesHasOneChildRowPerAlias) {
    const ProjectTreeModel model{project_with_aliases(), "/dev/Demo"};
    const auto core = model.find_target("core");
    ASSERT_EQ(model.rowCount(core), 2);
    EXPECT_EQ(text(model, model.index(0, 0, core)), "Demo::core");
    EXPECT_EQ(text(model, model.index(1, 0, core)), "Other::core");
    EXPECT_EQ(model.rowCount(model.find_target("app")), 0);
}

TEST(ProjectTreeModel, ValueOfAnAliasRowIsTheNameOfTheAliasedTarget) {
    const ProjectTreeModel model{project_with_aliases(), "/dev/Demo"};
    const auto alias = model.index(0, 0, model.find_target("core"));
    EXPECT_EQ(model.value(alias), "core");
    EXPECT_EQ(model.data(alias, ProjectTreeModel::ValueRole).toString(), "core");
    EXPECT_EQ(model.kind(alias), NodeKind::Alias);
    EXPECT_EQ(model.find_target("core"), model.parent(alias));
}

TEST(ProjectTreeModel, AliasRowIsBoldWhenItsTargetIsChanged) {
    const ProjectTreeModel changed{project_with_aliases(), "/dev/Demo", {"core"}};
    EXPECT_TRUE(changed.data(changed.index(1, 0, changed.find_target("core")), Qt::FontRole).toBool());
    const ProjectTreeModel unchanged{project_with_aliases(), "/dev/Demo", {"app"}};
    EXPECT_FALSE(unchanged.data(unchanged.index(1, 0, unchanged.find_target("core")), Qt::FontRole).toBool());
}

TEST(ProjectTreeFollow, CurrentTargetStaysWhenItIsStillThere) {
    EXPECT_EQ(followed_target(pending_project(), pending_project(), "app"), "app");
}

TEST(ProjectTreeFollow, RenamedTargetIsFollowed) {
    const Project renamed{{Directory{.source_path = ".", .targets = {"application", "core"}}},
                          {editable_target("application", 0), target("core", 0)}};
    const Project before{{Directory{.source_path = ".", .targets = {"app", "core"}}},
                         {editable_target("app", 0), target("core", 0)}};
    EXPECT_EQ(followed_target(before, renamed, "app"), "application");
    EXPECT_EQ(followed_target(renamed, before, "application"), "app");
}

TEST(ProjectTreeFollow, DeletedTargetIsFollowedByNoTarget) {
    const Project after{{Directory{.source_path = ".", .targets = {"core"}}}, {target("core", 0)}};
    EXPECT_EQ(followed_target(pending_project(), after, "app"), "");
}

TEST(ProjectTreeDirectory, DirectoryIndexIsFoundByItsSourcePath) {
    EXPECT_EQ(directory_index(pending_project(), "."), 0u);
    EXPECT_EQ(directory_index(pending_project(), "lib"), 1u);
    EXPECT_EQ(directory_index(pending_project(), "missing"), std::nullopt);
}
