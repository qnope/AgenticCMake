#include <gtest/gtest.h>

#include <expected>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "tool/namespace_edit.h"
#include "tool/project_tools.h"
#include "project_tools_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using namespace agentic_cmake::tool::project_tools_test;

namespace {

// The project `Demo`: the static libraries `core` and `util`, and the executable `app` that links `core`.
Project demo_project() {
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 1,
                .editable = true};
    Target util{.name = "util",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 3,
                .editable = true};
    Target app{.name = "app",
               .type = TargetType::Executable,
               .dependencies = {"core"},
               .definition_file = "CMakeLists.txt",
               .definition_line = 2,
               .editable = true};
    app.declared.links = {{.value = "core", .visibility = Visibility::Private, .call = {.file = "CMakeLists.txt"}}};
    return Project{{Directory{.source_path = ".", .targets = {"core", "util", "app"}}}, {core, util, app}, {}, "Demo"};
}

// Everything a pending project holds, to compare two of them.
struct PendingSnapshot {
    std::string name{};
    std::vector<std::vector<std::string>> directories{};
    std::vector<std::pair<std::string, TargetSettings>> targets{};
    std::vector<std::vector<DeclaringCall>> alias_calls{};
    Project::Aliases aliases{};
    std::vector<LinkedPackage> packages{};
    std::set<std::string, std::less<>> changed_targets{};
    std::vector<std::string> sources_to_create{};

    friend bool operator==(const PendingSnapshot&, const PendingSnapshot&) = default;
};

PendingSnapshot snapshot(const PendingProject& pending) {
    PendingSnapshot result{.name = pending.project.name(),
                           .aliases = pending.project.aliases(),
                           .packages = pending.packages,
                           .changed_targets = pending.changed_targets,
                           .sources_to_create = pending.sources_to_create};
    for (const auto& directory : pending.project.directories()) {
        result.directories.push_back(directory.targets);
    }
    for (const auto& target : pending.project.targets()) {
        result.targets.emplace_back(target.name, target.declared);
        auto& calls = result.alias_calls.emplace_back();
        for (const auto& alias : target.declared.aliases) {
            calls.push_back(alias.call);
        }
    }
    return result;
}

struct ProjectToolsAliasTest : ::testing::Test {
    MemoryPresets files;
    Calls calls;
    ProjectTools tools{calls.callbacks(), files.factory()};

    void SetUp() override { tools.loaded({.project = demo_project(), .source_folder = "/demo"}); }

    [[nodiscard]] Project::Aliases aliases() const { return tools.project().value().project.aliases(); }
};

TEST_F(ProjectToolsAliasTest, TheValueToolsAddRenameAndRemoveAnAliasWithTheirUndoTexts) {
    ASSERT_TRUE(tools.add_value("core", SettingCategory::Aliases, "Demo::core", Visibility::None).has_value());
    EXPECT_EQ(tools.state().undo_text, "Add alias");
    EXPECT_EQ(aliases(), (Project::Aliases{{"Demo::core", "core"}}));

    ASSERT_TRUE(tools.change_value("core", SettingCategory::Aliases, 0, "Demo::base").has_value());
    EXPECT_EQ(tools.state().undo_text, "Rename alias");
    EXPECT_EQ(aliases(), (Project::Aliases{{"Demo::base", "core"}}));

    ASSERT_TRUE(tools.remove_value("core", SettingCategory::Aliases, 0).has_value());
    EXPECT_EQ(tools.state().undo_text, "Remove alias");
    EXPECT_TRUE(aliases().empty());
}

TEST_F(ProjectToolsAliasTest, ARefusedAliasOrNamespaceGivesTheMessageAndPushesNothing) {
    const auto before = tools.state();

    EXPECT_EQ(tools.add_value("core", SettingCategory::Aliases, "app", Visibility::None),
              (std::unexpected{std::string{"app is already a target or an alias"}}));
    const auto refused_namespace = tools.add_namespace("bad name");

    ASSERT_FALSE(refused_namespace.has_value());
    EXPECT_EQ(refused_namespace.error(), add_namespace(tools.project().value(), "bad name").error());
    EXPECT_EQ(tools.state(), before);
}

// A1
TEST_F(ProjectToolsAliasTest, AnAliasThenANamespaceAreUndoneByTwoUndosGivingBackThePendingProject) {
    const auto before = snapshot(tools.project().value());
    ASSERT_TRUE(tools.add_value("core", SettingCategory::Aliases, "Demo::core", Visibility::None).has_value());
    ASSERT_TRUE(tools.add_namespace("Demo").has_value());
    EXPECT_EQ(tools.state().undo_text, "Add namespace");

    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_EQ(tools.state().undo_text, "Add alias");
    ASSERT_TRUE(tools.undo().has_value());

    EXPECT_TRUE(snapshot(tools.project().value()) == before);
    EXPECT_EQ(tools.state().undo_text, "");
}

TEST_F(ProjectToolsAliasTest, AddNamespacePushesTheEditOfTheNamespaceAndUndoGivesBackThePendingProject) {
    const auto before = tools.project().value();
    const auto expected = add_namespace(before, "Demo");

    ASSERT_TRUE(tools.add_namespace("Demo").has_value());
    ASSERT_TRUE(expected.has_value());
    EXPECT_EQ(tools.state().undo_text, "Add namespace");
    EXPECT_TRUE(snapshot(tools.project().value()) == snapshot(*expected));
    EXPECT_EQ(tools.target("app").value().declared.links[0].value, "Demo::core");

    ASSERT_TRUE(tools.undo().has_value());
    EXPECT_TRUE(snapshot(tools.project().value()) == snapshot(before));
}

TEST_F(ProjectToolsAliasTest, ProjectGivesTheProjectNameAndTargetTheAliasesOfTheTarget) {
    ASSERT_TRUE(tools.add_value("core", SettingCategory::Aliases, "Demo::core", Visibility::None).has_value());

    EXPECT_EQ(tools.project().value().project.name(), "Demo");
    EXPECT_EQ(tools.target("core").value().declared.aliases,
              (std::vector<SettingValue>{{.value = "Demo::core"}}));
}

}  // namespace
