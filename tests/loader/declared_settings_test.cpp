#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/block_condition.h"
#include "loader/declared_settings.h"
#include "model/project.h"

namespace agentic_cmake::loader {
namespace {

using model::Directory;
using model::Project;
using model::SettingValue;
using model::Target;
using model::TargetSettings;
using model::Visibility;

const TargetSettings AppDeclared{.compile_definitions = {{.value = "A=1", .visibility = Visibility::Private}},
                                 .sources = {{.value = "main.cpp", .visibility = Visibility::Private}}};
const TargetSettings AppEffective{.compile_definitions = {{.value = "A=1"}}, .sources = {{.value = "main.cpp"}}};

// A project loaded by cmake: effective settings, no declared ones.
Project cmake_project() {
    return Project{{Directory{.source_path = ".", .targets = {"app", "generated"}}},
                   {Target{.name = "app", .dependencies = {"core"}, .definition_line = 3, .effective = AppEffective},
                    Target{.name = "generated", .effective = TargetSettings{}}}};
}

// The same project read by the static reader: declared settings, an alias, and a target cmake does not give.
Project static_project() {
    return Project{{Directory{.source_path = ".", .targets = {"other", "app"}}},
                   {Target{.name = "other", .declared = {.links = {{.value = "m"}}}},
                    Target{.name = "app", .definition_line = 99, .declared = AppDeclared}},
                   Project::Aliases{{"demo::app", "app"}}};
}

TEST(DeclaredSettings, CopiesTheDeclaredSettingsByNameAndKeepsTheEffectiveOnes) {
    const auto merged = with_declared_settings(cmake_project(), static_project());

    ASSERT_EQ(merged.targets().size(), 2U);
    const auto app = merged.find_target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->declared, AppDeclared);
    EXPECT_EQ(app->effective, std::optional{AppEffective});
    EXPECT_EQ(app->dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(app->definition_line, 3);
    EXPECT_EQ(merged.directories().size(), 1U);
    EXPECT_EQ(merged.directories().at(0).targets, (std::vector<std::string>{"app", "generated"}));
    EXPECT_FALSE(merged.find_target("other").has_value());
}

TEST(DeclaredSettings, TargetMissingFromTheStaticProjectKeepsEmptyDeclaredSettings) {
    const auto merged = with_declared_settings(cmake_project(), static_project());

    const auto generated = merged.find_target("generated");
    ASSERT_TRUE(generated.has_value());
    EXPECT_EQ(generated->declared, TargetSettings{});
    EXPECT_EQ(generated->effective, std::optional{TargetSettings{}});
}

TEST(DeclaredSettings, TakesTheAliasesOfTheStaticProject) {
    const auto merged = with_declared_settings(cmake_project(), static_project());

    EXPECT_EQ(merged.aliases(), (Project::Aliases{{"demo::app", "app"}}));
}

TEST(DeclaredSettings, TakesTheChainsTheDirectoryConditionsAndTheOptionsOfTheStaticProject) {
    const cmake::BlockCondition with_tests{.option = cmake::OptionTerm{.name = "ENABLE_TESTS"}};
    const std::vector<cmake::ChainConditions> chains{{with_tests, std::nullopt}};
    const std::vector<model::DeclaredOption> options{{.name = "ENABLE_TESTS", .help = "Build the tests"}};
    const Project loaded{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                          Directory{.source_path = "tests", .parent = 0}},
                         {Target{.name = "app"}}};
    Target app{.name = "app", .chains = chains};
    const Project read{{Directory{.source_path = ".", .subdirectories = {1}, .condition_editable = true},
                        Directory{.source_path = "tests", .parent = 0, .condition = with_tests,
                                  .condition_editable = true}},
                       {app},
                       {},
                       options};

    const auto merged = with_declared_settings(loaded, read);

    EXPECT_EQ(merged.find_target("app")->chains, chains);
    EXPECT_EQ(merged.options(), options);
    EXPECT_FALSE(merged.directories().at(0).condition.has_value());
    EXPECT_TRUE(merged.directories().at(0).condition_editable);
    EXPECT_EQ(merged.directories().at(1).condition, std::optional{with_tests});
    EXPECT_TRUE(merged.directories().at(1).condition_editable);
    EXPECT_EQ(merged.directories().at(1).targets, std::vector<std::string>{});
}

}  // namespace
}  // namespace agentic_cmake::loader
