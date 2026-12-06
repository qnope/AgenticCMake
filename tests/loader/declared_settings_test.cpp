#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "loader/declared_settings.h"
#include "model/project.h"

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

}  // namespace
}  // namespace agentic_cmake::loader
