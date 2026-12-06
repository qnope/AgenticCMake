#include <gtest/gtest.h>

#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "edit_tools_test_helpers.h"
#include "tool/command_stack.h"
#include "tool/condition_edits.h"
#include "tool/edit_commands.h"
#include "tool/namespace_edit.h"
#include "tool/project_edits.h"
#include "tool/target_structure_edits.h"
#include "tool/target_tools.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

SettingValue unlocked(std::string value, Visibility visibility) {
    return {.value = std::move(value), .visibility = visibility, .call = {.file = "CMakeLists.txt", .line = 2}};
}

// `app` has the definitions `ONE` and `TWO`; `core` is a static library. No link between them.
PendingProject sample_pending() {
    Target app{.name = "app",
               .type = TargetType::Executable,
               .definition_file = "CMakeLists.txt",
               .definition_line = 1,
               .editable = true};
    app.declared.compile_definitions = {unlocked("ONE", Visibility::Private), unlocked("TWO", Visibility::Private)};
    Target core{.name = "core",
                .type = TargetType::StaticLibrary,
                .definition_file = "CMakeLists.txt",
                .definition_line = 5,
                .editable = true};
    return {.project = Project{{Directory{.source_path = ".", .targets = {"app", "core"}}}, {app, core}}};
}

std::vector<std::string> names(const PendingProject& pending) {
    std::vector<std::string> result;
    for (const auto& target : pending.project.targets()) {
        result.push_back(target.name);
    }
    return result;
}

// What the edits change in a project: per directory its targets, per target its name, type and declared values.
struct Summary {
    std::vector<std::vector<std::string>> directories;
    std::vector<std::tuple<std::string, TargetType, TargetSettings>> targets;

    friend bool operator==(const Summary&, const Summary&) = default;
};

Summary summary(const Project& project) {
    Summary result;
    for (const auto& directory : project.directories()) {
        result.directories.push_back(directory.targets);
    }
    for (const auto& target : project.targets()) {
        result.targets.emplace_back(target.name, target.type, target.declared);
    }
    return result;
}

std::vector<SettingValue> definitions(const PendingProject& pending) {
    return pending.project.find_target("app").value_or(Target{}).declared.compile_definitions;
}

class TargetToolsTest : public ::testing::Test {
protected:
    // Checks that the result is refused with `message` and that nothing was pushed.
    void expect_refused(const std::expected<void, std::string>& result, const std::string& message) {
        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), message);
        EXPECT_FALSE(stack.can_undo());
        EXPECT_TRUE(summary(session.pending().project) == summary(sample_pending().project));
    }

    // Checks that the result is a success that pushed one edit named `text` giving `expected`.
    void expect_pushed(const std::expected<void, std::string>& result, const std::string& text,
                       const EditResult& expected) {
        ASSERT_TRUE(result.has_value()) << result.error();
        ASSERT_TRUE(expected.has_value()) << expected.error();
        EXPECT_EQ(stack.undo_text(), text);
        EXPECT_TRUE(summary(session.pending().project) == summary(expected->project));
        EXPECT_EQ(session.pending().packages, expected->packages);
        EXPECT_EQ(session.pending().sources_to_create, expected->sources_to_create);
    }

    CommandStack stack;
    EditSession session{stack, sample_pending()};
    TargetTools tools{session};
};

}  // namespace

TEST_F(TargetToolsTest, CreateTargetPushesTheNewTargetNamedNewTarget) {
    const NewTarget request{.name = "util", .type = TargetType::StaticLibrary};

    const auto result = tools.create_target(request);

    expect_pushed(result, "New target", create_target(sample_pending(), request));
    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "core", "util"}));
}

TEST_F(TargetToolsTest, CreateTargetWithANameAlreadyUsedIsRefusedWithTheMessageOfTheEdit) {
    const NewTarget request{.name = "core", .type = TargetType::StaticLibrary};

    expect_refused(tools.create_target(request), create_target(sample_pending(), request).error());
}

TEST_F(TargetToolsTest, DeleteTargetPushesTheDeletionNamedDeleteTarget) {
    expect_pushed(tools.delete_target("core"), "Delete target", delete_target(sample_pending(), "core"));
    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app"}));
}

TEST_F(TargetToolsTest, RenameTargetPushesTheRenamingNamedRenameTarget) {
    expect_pushed(tools.rename_target("core", "base"), "Rename target",
                  rename_target(sample_pending(), "core", "base"));
    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "base"}));
}

TEST_F(TargetToolsTest, ChangeTargetTypePushesTheNewTypeNamedChangeTargetType) {
    expect_pushed(tools.change_target_type("core", TargetType::SharedLibrary), "Change target type",
                  change_type(sample_pending(), "core", TargetType::SharedLibrary));
    EXPECT_EQ(session.pending().project.find_target("core")->type, TargetType::SharedLibrary);
}

TEST_F(TargetToolsTest, EveryToolOnAnUnknownTargetIsRefusedWithUnknownTarget) {
    const auto message = std::string{"Unknown target missing"};
    expect_refused(tools.delete_target("missing"), message);
    expect_refused(tools.rename_target("missing", "other"), message);
    expect_refused(tools.change_target_type("missing", TargetType::SharedLibrary), message);
    expect_refused(
        tools.add_value("missing", SettingCategory::CompileDefinitions, "THREE", Visibility::Private), message);
    expect_refused(tools.remove_value("missing", SettingCategory::CompileDefinitions, 0), message);
    expect_refused(tools.change_value("missing", SettingCategory::CompileDefinitions, 0, "X"), message);
    expect_refused(tools.change_visibility("missing", SettingCategory::CompileDefinitions, 0, Visibility::Public),
                   message);
    expect_refused(tools.add_source("missing", "missing.cpp"), message);
    expect_refused(tools.link_package("missing", {.port = "fmt", .imported_target = "fmt::fmt"}, Visibility::Private),
                   message);
}

TEST_F(TargetToolsTest, AddValuePushesTheValueNamedAddValue) {
    expect_pushed(tools.add_value("app", SettingCategory::CompileDefinitions, "THREE", Visibility::Private),
                  "Add value",
                  add_value(sample_pending(), "app", SettingCategory::CompileDefinitions, "THREE",
                            Visibility::Private));
    ASSERT_EQ(definitions(session.pending()).size(), 3U);
    EXPECT_EQ(definitions(session.pending())[2].value, "THREE");
}

TEST_F(TargetToolsTest, AddValueToTheLinksPushesTheLinkNamedAddLink) {
    expect_pushed(tools.add_value("app", SettingCategory::Links, "core", Visibility::Private), "Add link",
                  add_value(sample_pending(), "app", SettingCategory::Links, "core", Visibility::Private));
}

TEST_F(TargetToolsTest, ChangeValuePushesTheNewTextNamedChangeValue) {
    expect_pushed(tools.change_value("app", SettingCategory::CompileDefinitions, 1, "DEUX"), "Change value",
                  change_value(sample_pending(), "app", SettingCategory::CompileDefinitions, 1, "DEUX"));
    EXPECT_EQ(definitions(session.pending())[1].value, "DEUX");
}

TEST_F(TargetToolsTest, ChangeVisibilityPushesTheNewVisibilityNamedChangeVisibility) {
    expect_pushed(tools.change_visibility("app", SettingCategory::CompileDefinitions, 0, Visibility::Public),
                  "Change visibility",
                  change_visibility(sample_pending(), "app", SettingCategory::CompileDefinitions, 0,
                                    Visibility::Public));
    EXPECT_EQ(definitions(session.pending())[0].visibility, Visibility::Public);
}

TEST_F(TargetToolsTest, RemoveValuePushesTheRemovalNamedRemoveValues) {
    expect_pushed(tools.remove_value("app", SettingCategory::CompileDefinitions, 0), "Remove values",
                  remove_value(sample_pending(), "app", SettingCategory::CompileDefinitions, 0));
    ASSERT_EQ(definitions(session.pending()).size(), 1U);
    EXPECT_EQ(definitions(session.pending())[0].value, "TWO");
}

TEST_F(TargetToolsTest, AnIndexPastTheEndIsRefusedAndPushesNothing) {
    const auto message = remove_value(sample_pending(), "app", SettingCategory::CompileDefinitions, 2).error();
    expect_refused(tools.change_value("app", SettingCategory::CompileDefinitions, 2, "X"), message);
    expect_refused(tools.change_visibility("app", SettingCategory::CompileDefinitions, 2, Visibility::Public),
                   message);
    expect_refused(tools.remove_value("app", SettingCategory::CompileDefinitions, 2), message);
}

TEST_F(TargetToolsTest, AddSourceOfAFileNotOnDiskPutsItInTheSourcesToCreate) {
    const auto path = std::string{"target_tools_test_not_on_disk.cpp"};

    expect_pushed(tools.add_source("app", path), "Add source", add_source(sample_pending(), "app", path));
    EXPECT_EQ(session.pending().sources_to_create, (std::vector<std::string>{path}));
}

TEST_F(TargetToolsTest, LinkPackageRecordsThePackageAndAddsTheLink) {
    const LinkedPackage fmt{.port = "fmt", .find_package_name = "fmt", .imported_target = "fmt::fmt"};

    expect_pushed(tools.link_package("app", fmt, Visibility::Private), "Link package",
                  link_package(sample_pending(), "app", fmt, Visibility::Private));
    EXPECT_EQ(session.pending().packages, (std::vector<LinkedPackage>{fmt}));
    EXPECT_EQ(session.pending().project.find_target("app")->declared.links,
              (std::vector<SettingValue>{{.value = "fmt::fmt", .visibility = Visibility::Private}}));
}

// The pending project of sample_pending() once `core` has the alias `Demo::core`.
EditResult with_core_alias() {
    return add_value(sample_pending(), "core", SettingCategory::Aliases, "Demo::core", Visibility::None);
}

TEST_F(TargetToolsTest, AddValueToTheAliasesPushesTheAliasNamedAddAlias) {
    expect_pushed(tools.add_value("core", SettingCategory::Aliases, "Demo::core", Visibility::None), "Add alias",
                  with_core_alias());
    EXPECT_EQ(session.pending().project.aliases(), (Project::Aliases{{"Demo::core", "core"}}));
}

TEST_F(TargetToolsTest, ChangeValueOfAnAliasPushesTheNewNameNamedRenameAlias) {
    ASSERT_TRUE(tools.add_value("core", SettingCategory::Aliases, "Demo::core", Visibility::None).has_value());

    expect_pushed(tools.change_value("core", SettingCategory::Aliases, 0, "Demo::base"), "Rename alias",
                  with_core_alias().and_then([](const PendingProject& pending) {
                      return change_value(pending, "core", SettingCategory::Aliases, 0, "Demo::base");
                  }));
    EXPECT_EQ(session.pending().project.aliases(), (Project::Aliases{{"Demo::base", "core"}}));
}

TEST_F(TargetToolsTest, RemoveValueOfAnAliasPushesTheRemovalNamedRemoveAlias) {
    ASSERT_TRUE(tools.add_value("core", SettingCategory::Aliases, "Demo::core", Visibility::None).has_value());

    expect_pushed(tools.remove_value("core", SettingCategory::Aliases, 0), "Remove alias",
                  with_core_alias().and_then([](const PendingProject& pending) {
                      return remove_value(pending, "core", SettingCategory::Aliases, 0);
                  }));
    EXPECT_TRUE(session.pending().project.aliases().empty());
}

TEST_F(TargetToolsTest, ARefusedAliasIsRefusedWithTheMessageOfTheEditAndPushesNothing) {
    const auto message =
        add_value(sample_pending(), "core", SettingCategory::Aliases, "app", Visibility::None).error();

    expect_refused(tools.add_value("core", SettingCategory::Aliases, "app", Visibility::None), message);
    EXPECT_EQ(message, "app is already a target or an alias");
}

TEST_F(TargetToolsTest, AddNamespacePushesTheNamespaceNamedAddNamespace) {
    expect_pushed(tools.add_namespace("Demo"), "Add namespace", add_namespace(sample_pending(), "Demo"));
    EXPECT_EQ(session.pending().project.aliases(), (Project::Aliases{{"Demo::core", "core"}}));
}

TEST_F(TargetToolsTest, ARefusedNamespaceIsRefusedWithTheMessageOfTheEditAndPushesNothing) {
    expect_refused(tools.add_namespace("bad name"), add_namespace(sample_pending(), "bad name").error());
}

// A1: four edits through the tools, and four undos give back the loaded project.
TEST_F(TargetToolsTest, FourEditsAreUndoneByFourUndos) {
    ASSERT_TRUE(tools.create_target({.name = "util", .type = TargetType::StaticLibrary}).has_value());
    ASSERT_TRUE(tools.rename_target("core", "base").has_value());
    ASSERT_TRUE(tools.add_value("app", SettingCategory::Links, "base", Visibility::Private).has_value());
    ASSERT_TRUE(tools.delete_target("util").has_value());

    EXPECT_EQ(names(session.pending()), (std::vector<std::string>{"app", "base"}));
    EXPECT_EQ(session.pending().project.find_target("app")->declared.links,
              (std::vector<SettingValue>{{.value = "base", .visibility = Visibility::Private}}));
    EXPECT_EQ(session.state().pending_edits, 4);

    for (int undo = 0; undo < 4; ++undo) {
        stack.undo();
    }
    EXPECT_FALSE(stack.can_undo());
    EXPECT_TRUE(summary(session.pending().project) == summary(sample_pending().project));
}

namespace {

// The condition tools, on the project of option_test_project.h (app: /W4 is compile option 2, in `if(MSVC)`).
class TargetConditionToolsTest : public pending_snapshot::EditToolsTest {
protected:
    TargetTools tools{session};
};

}  // namespace

TEST_F(TargetConditionToolsTest, SetConditionPushesOneCommandNamedSetCondition) {
    const ConditionRequest request{.block = NewBlock{option_test::san()}};

    expect_pushed(tools.set_condition("app", SettingCategory::CompileOptions, 2, request), "Set condition",
                  set_condition(before, "app", SettingCategory::CompileOptions, 2, request));
}

TEST_F(TargetConditionToolsTest, SetDirectoryConditionPushesOneCommandNamedSetDirectoryCondition) {
    expect_pushed(tools.set_directory_condition("src", option_test::msvc()), "Set directory condition",
                  set_directory_condition(before, "src", option_test::msvc()));
}

TEST_F(TargetConditionToolsTest, ARefusedConditionPushesNothingAndGivesTheMessageOfTheEdit) {
    const agentic_cmake::cmake::BlockCondition undeclared{
        .option = agentic_cmake::cmake::OptionTerm{.name = "MISSING"}};
    const ConditionRequest request{.block = NewBlock{undeclared}};

    expect_refused(tools.set_condition("app", SettingCategory::CompileOptions, 2, request),
                   set_condition(before, "app", SettingCategory::CompileOptions, 2, request).error());
    expect_refused(tools.set_directory_condition(".", option_test::san()),
                   set_directory_condition(before, ".", option_test::san()).error());
    expect_refused(tools.set_condition("missing", SettingCategory::CompileOptions, 0, {}), "Unknown target missing");
}
