#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/block_condition.h"
#include "loader/declared_settings.h"
#include "model/project.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using model::AutoOrigin;
using model::Directory;
using model::Project;
using model::ProjectAutoSource;
using model::ProjectQtAuto;
using model::TargetQtAuto;
using model::SettingValue;
using model::Target;
using model::TargetSettings;
using model::Visibility;

const TargetSettings AppDeclared{.compile_definitions = {{.value = "A=1", .visibility = Visibility::Private}},
                                 .sources = {{.value = "main.cpp", .visibility = Visibility::Private}},
                                 .aliases = {{.value = "demo::app", .call = {.file = "CMakeLists.txt", .line = 100}}}};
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
                   Project::Aliases{{"demo::app", "app"}}, "Demo"};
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
    EXPECT_EQ(merged.find_target("app")->declared.aliases, AppDeclared.aliases);
}

TEST(DeclaredSettings, TakesTheProjectNameOfTheStaticProject) {
    EXPECT_EQ(with_declared_settings(cmake_project(), static_project()).name(), "Demo");
}

const TargetQtAuto AppQtAuto{
    .moc = {.on = true, .origin = AutoOrigin::Written, .call = {.file = "CMakeLists.txt", .line = 4}}};
const TargetQtAuto CoreQtAuto{.uic = {.on = true, .origin = AutoOrigin::Inherited}};
const TargetSettings AppQtDeclared{.resources = {{.value = "a.png"}}};

// The File API targets `app` and `core`: no AUTO* state, no resource.
Project cmake_qt_project() {
    return Project{{Directory{.source_path = ".", .targets = {"app", "core", "generated"}}},
                   {Target{.name = "app", .effective = TargetSettings{}},
                    Target{.name = "core", .effective = TargetSettings{}},
                    Target{.name = "generated", .effective = TargetSettings{}}}};
}

// The static project: `app` has AUTOMOC written ON and the resource a.png, `core` AUTOUIC inherited ON,
// and the project has AUTOMOC ON from set().
Project static_qt_project() {
    return Project{{Directory{.source_path = ".", .targets = {"app", "core"}}},
                   {Target{.name = "app", .declared = AppQtDeclared, .qt_auto = AppQtAuto},
                    Target{.name = "core", .qt_auto = CoreQtAuto}},
                   {},
                   {},
                   ProjectQtAuto{.moc = {.on = true, .source = ProjectAutoSource::Set}}};
}

TEST(DeclaredSettings, TargetsTakeTheQtAutoStatesAndResourcesOfTheStaticProject) {
    const auto merged = with_declared_settings(cmake_qt_project(), static_qt_project());

    const auto app = merged.find_target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->qt_auto, AppQtAuto);
    EXPECT_EQ(app->declared.resources, (std::vector<SettingValue>{{.value = "a.png"}}));
    const auto core = merged.find_target("core");
    ASSERT_TRUE(core.has_value());
    EXPECT_EQ(core->qt_auto, CoreQtAuto);
    EXPECT_TRUE(core->declared.resources.empty());
}

TEST(DeclaredSettings, TargetMissingFromTheStaticProjectKeepsTheDefaultQtAutoStatesAndNoResource) {
    const auto merged = with_declared_settings(cmake_qt_project(), static_qt_project());

    const auto generated = merged.find_target("generated");
    ASSERT_TRUE(generated.has_value());
    EXPECT_EQ(generated->qt_auto, TargetQtAuto{});
    EXPECT_TRUE(generated->declared.resources.empty());
}

TEST(DeclaredSettings, TakesTheQtAutoSwitchesOfTheStaticProject) {
    const auto merged = with_declared_settings(cmake_qt_project(), static_qt_project());

    EXPECT_EQ(merged.qt_auto(), (ProjectQtAuto{.moc = {.on = true, .source = ProjectAutoSource::Set}}));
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
                       {},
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

// T7 A1: `tests` is under `if(ENABLE_TESTS)` with ENABLE_TESTS OFF, so cmake does not read it.
TEST(DeclaredSettings, DirectoryThatCMakeDidNotReadIsTakenFromTheStaticProjectWithItsConditionAndTargets) {
    const cmake::BlockCondition with_tests{.option = cmake::OptionTerm{.name = "ENABLE_TESTS"}};
    const Project loaded{{Directory{.source_path = ".", .targets = {"app"}}}, {Target{.name = "app"}}};
    const Project read{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                        Directory{.source_path = "tests", .parent = 0, .subdirectories = {2}, .targets = {"t"},
                                  .condition = with_tests, .condition_editable = true},
                        Directory{.source_path = "tests/unit", .parent = 1, .targets = {"u"}}},
                       {Target{.name = "app"},
                        Target{.name = "t", .directory = 1, .definition_file = "tests/CMakeLists.txt",
                               .definition_line = 1, .conditional = true},
                        Target{.name = "u", .directory = 2, .conditional = false}}};

    const auto merged = with_declared_settings(loaded, read);

    ASSERT_EQ(merged.directories().size(), 3U);
    EXPECT_EQ(merged.directories().at(0).subdirectories, std::vector<std::size_t>{1});
    const auto& tests = merged.directories().at(1);
    EXPECT_EQ(tests.source_path, "tests");
    EXPECT_EQ(tests.parent, std::optional<std::size_t>{0});
    EXPECT_EQ(tests.condition, std::optional{with_tests});
    EXPECT_TRUE(tests.condition_editable);
    EXPECT_EQ(tests.targets, std::vector<std::string>{"t"});
    EXPECT_EQ(tests.subdirectories, std::vector<std::size_t>{2});
    EXPECT_EQ(merged.directories().at(2).parent, std::optional<std::size_t>{1});
    const auto t = merged.find_target("t");
    ASSERT_TRUE(t.has_value());
    EXPECT_EQ(t->directory, 1U);
    EXPECT_EQ(t->definition_file, "tests/CMakeLists.txt");
    EXPECT_TRUE(t->conditional);
    const auto u = merged.find_target("u");
    ASSERT_TRUE(u.has_value());
    EXPECT_EQ(u->directory, 2U);
    EXPECT_TRUE(u->conditional);
}

// Real test 3 (run3/projects/ext): cmake gives the directory of `add_subdirectory(../extlib extlib_bin)` once,
// with its absolute path, external; the static reading must not add it a second time as an editable directory.
TEST(DeclaredSettings, DirectoryOutsideTheSourceFolderIsListedOnceAsExternal) {
    const Project loaded{{Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}},
                          Directory{.source_path = "/work/ext/extlib", .parent = 0, .targets = {"extlib"},
                                    .external = true}},
                         {Target{.name = "app"}, Target{.name = "extlib", .directory = 1, .external = true}}};
    const auto read = static_reader_test::read(
        {{"CMakeLists.txt", "add_executable(app main.cpp)\nadd_subdirectory(../extlib extlib_bin)\n"
                            "target_link_libraries(app PRIVATE extlib)\n"},
         {"../extlib/CMakeLists.txt", "option(EXT_OPT \"an external option\" ON)\nadd_library(extlib INTERFACE)\n"}});

    const auto merged = with_declared_settings(loaded, read.project);

    ASSERT_EQ(merged.directories().size(), 2U);
    EXPECT_TRUE(merged.directories().at(1).external);
    EXPECT_FALSE(merged.directories().at(1).condition_editable);
    EXPECT_TRUE(merged.options().empty());
}

}  // namespace
}  // namespace agentic_cmake::loader
