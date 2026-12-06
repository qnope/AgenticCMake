#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "model/qt_auto.h"

using namespace agentic_cmake::model;
using agentic_cmake::cmake::BlockCondition;
using agentic_cmake::cmake::ChainConditions;
using agentic_cmake::cmake::Compiler;
using agentic_cmake::cmake::CompilerTerm;
using agentic_cmake::cmake::Configuration;
using agentic_cmake::cmake::ConfigurationTerm;
using agentic_cmake::cmake::OptionTerm;

namespace {

Project make_project() {
    return Project{
        {
            Directory{.source_path = ".", .parent = std::nullopt, .subdirectories = {1}, .targets = {"app"}},
            Directory{.source_path = "lib", .parent = 0, .subdirectories = {}, .targets = {"core"}},
        },
        {
            Target{.name = "app", .type = TargetType::Executable, .directory = 0,
                   .dependencies = {"core"}, .definition_file = "CMakeLists.txt", .definition_line = 4},
            Target{.name = "core", .type = TargetType::StaticLibrary, .directory = 1,
                   .dependencies = {}, .definition_file = "lib/CMakeLists.txt", .definition_line = 1},
        }};
}

}  // namespace

TEST(ProjectModel, DirectoriesKnowTheirParentAndSubdirectories) {
    const auto project = make_project();
    const auto& root = project.directories().at(0);
    const auto& lib = project.directories().at(1);

    EXPECT_EQ(root.source_path, ".");
    EXPECT_EQ(root.parent, std::nullopt);
    EXPECT_EQ(root.subdirectories, std::vector<std::size_t>{1});
    EXPECT_EQ(root.targets, std::vector<std::string>{"app"});
    EXPECT_EQ(lib.source_path, "lib");
    EXPECT_EQ(lib.parent, std::optional<std::size_t>{0});
    EXPECT_TRUE(lib.subdirectories.empty());
    EXPECT_EQ(lib.targets, std::vector<std::string>{"core"});
}

TEST(ProjectModel, TargetFieldsAreReturnedAsGiven) {
    const auto project = make_project();
    const auto app = project.find_target("app");

    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->name, "app");
    EXPECT_EQ(app->type, TargetType::Executable);
    EXPECT_EQ(project.directories().at(app->directory).source_path, ".");
    EXPECT_EQ(app->dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(app->definition_file, "CMakeLists.txt");
    EXPECT_EQ(app->definition_line, 4);
    EXPECT_EQ(project.targets().size(), 2U);
}

TEST(ProjectModel, FindTargetByName) {
    const auto project = make_project();

    const auto core = project.find_target("core");
    ASSERT_TRUE(core.has_value());
    EXPECT_EQ(core->type, TargetType::StaticLibrary);
    EXPECT_EQ(project.directories().at(core->directory).source_path, "lib");
    EXPECT_FALSE(project.find_target("unknown").has_value());
}

TEST(ProjectModel, TargetBuiltAsExternalIsExternal) {
    const Project project{{Directory{.source_path = "."}}, {Target{.name = "zlib", .external = true}}};

    const auto zlib = project.find_target("zlib");
    ASSERT_TRUE(zlib.has_value());
    EXPECT_TRUE(zlib->external);
    EXPECT_TRUE(project.targets().at(0).external);
}

TEST(ProjectModel, TargetBuiltWithoutExternalIsNotExternal) {
    const auto project = make_project();

    const auto app = project.find_target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_FALSE(app->external);
}

TEST(ProjectModel, DirectoryBuiltAsExternalIsExternal) {
    const Project project{
        {Directory{.source_path = "."}, Directory{.source_path = "build/_deps/googletest-src", .external = true}},
        {}};

    EXPECT_FALSE(project.directories().at(0).external);
    EXPECT_TRUE(project.directories().at(1).external);
}

TEST(ProjectModel, DefaultTargetIsNotConditional) {
    const Target target{};

    EXPECT_FALSE(target.conditional);
}

TEST(ProjectModel, TargetBuiltAsConditionalIsConditional) {
    const Project project{{Directory{.source_path = "."}},
                          {Target{.name = "gui", .conditional = true}, Target{.name = "core"}}};

    const auto gui = project.find_target("gui");
    ASSERT_TRUE(gui.has_value());
    EXPECT_TRUE(gui->conditional);
    EXPECT_TRUE(project.targets().at(0).conditional);
    EXPECT_FALSE(project.targets().at(1).conditional);
}

TEST(ProjectModel, DefaultTargetHasEmptyDeclaredAndNoEffectiveSettings) {
    const Target target{};

    EXPECT_EQ(target.declared, TargetSettings{});
    EXPECT_FALSE(target.effective.has_value());
}

TEST(ProjectModel, TargetSettingsAreReturnedAsGiven) {
    const TargetSettings declared{
        .links = {{.value = "core", .visibility = Visibility::Public}, {.value = "m"}},
        .compile_features = {{.value = "cxx_std_26", .visibility = Visibility::Public}},
        .compile_definitions = {{.value = "A=1", .visibility = Visibility::Private},
                                {.value = "B", .visibility = Visibility::Private}},
        .include_directories = {{.value = "inc", .visibility = Visibility::Interface}},
        .compile_options = {{.value = "-Wall", .visibility = Visibility::Private}},
        .sources = {{.value = "main.cpp", .visibility = Visibility::Private}},
    };
    const TargetSettings effective{
        .links = {{.value = "core"}},
        .compile_features = {{.value = "CXX 26"}},
        .compile_definitions = {{.value = "A=1"}, {.value = "B"}},
        .include_directories = {{.value = "/src/inc"}},
        .compile_options = {{.value = "-Wall"}, {.value = "-g"}},
        .sources = {{.value = "main.cpp"}},
    };
    const Project project{{Directory{.source_path = "."}},
                          {Target{.name = "app", .declared = declared, .effective = effective}, Target{.name = "core"}}};

    const auto app = project.find_target("app");
    ASSERT_TRUE(app.has_value());
    EXPECT_EQ(app->declared, declared);
    EXPECT_EQ(app->effective, std::optional<TargetSettings>{effective});
    EXPECT_EQ(app->declared.links.at(0).value, "core");
    EXPECT_EQ(app->declared.links.at(0).visibility, Visibility::Public);
    EXPECT_EQ(app->declared.links.at(1).visibility, Visibility::None);
    EXPECT_EQ(app->declared.include_directories.at(0).visibility, Visibility::Interface);
    EXPECT_EQ(app->effective->compile_options.at(1).value, "-g");
    EXPECT_EQ(project.targets().at(0).declared, declared);
    EXPECT_EQ(project.targets().at(0).effective, std::optional<TargetSettings>{effective});
    EXPECT_EQ(project.targets().at(1).declared, TargetSettings{});
    EXPECT_FALSE(project.targets().at(1).effective.has_value());
}

TEST(ProjectModel, ProjectBuiltWithoutAliasesHasNone) {
    const auto project = make_project();

    EXPECT_TRUE(project.aliases().empty());
}

TEST(ProjectModel, AliasesAreReturnedAsGiven) {
    const Project::Aliases aliases{{"demo::core", "core"}, {"demo::app", "app"}};
    const Project project{make_project().directories(), make_project().targets(), aliases};

    EXPECT_EQ(project.aliases(), aliases);
    EXPECT_EQ(project.aliases().at("demo::core"), "core");
    EXPECT_EQ(project.targets().size(), 2U);
}

namespace {

const BlockCondition Msvc{.compiler = CompilerTerm{.compilers = {Compiler::Msvc}}};
const ConfigurationTerm DebugOnly{.configurations = {Configuration::Debug}};

SettingValue private_value(std::string value) {
    return {.value = std::move(value), .visibility = Visibility::Private};
}

SettingValue in_branch(std::string value, std::size_t chain, std::size_t branch) {
    auto result = private_value(std::move(value));
    result.branch = ChainBranch{.chain = chain, .branch = branch};
    return result;
}

DeclaredOption sanitizers_option() {
    return {.name = "ENABLE_SANITIZERS", .help = "Build with sanitizers", .default_on = true,
            .file = "CMakeLists.txt", .line = 5, .editable = true};
}

// `app` has the chain `if(MSVC)` / `else()` with `/W4` in the `if` branch and `-Wall` in the `else`;
// `tests/` is added only with ENABLE_TESTS; ENABLE_TESTS and ENABLE_SANITIZERS are declared options.
Project conditional_project() {
    Target app{.name = "app", .type = TargetType::Executable, .definition_file = "CMakeLists.txt"};
    app.chains = {ChainConditions{Msvc, std::nullopt}};
    app.declared.compile_options = {in_branch("/W4", 0, 0), in_branch("-Wall", 0, 1)};
    return Project{
        {Directory{.source_path = ".", .subdirectories = {1}, .targets = {"app"}, .condition_editable = true},
         Directory{.source_path = "tests", .parent = 0,
                   .condition = BlockCondition{.option = OptionTerm{.name = "ENABLE_TESTS"}},
                   .condition_editable = true}},
        {app},
        {},
        {},
        {},
        {DeclaredOption{.name = "ENABLE_TESTS", .help = "Build the tests", .file = "CMakeLists.txt", .line = 4,
                        .editable = true},
         sanitizers_option()}};
}

}  // namespace

TEST(ProjectModel, ValuesThatDifferOnlyByTheirBranchAreNotEqual) {
    EXPECT_NE(in_branch("-Wall", 0, 0), private_value("-Wall"));
    EXPECT_NE(in_branch("-Wall", 0, 0), in_branch("-Wall", 0, 1));
    EXPECT_NE(in_branch("-Wall", 0, 0), in_branch("-Wall", 1, 0));
}

TEST(ProjectModel, ValuesThatDifferOnlyByTheirConfigurationAreNotEqual) {
    auto debug = private_value("-O0");
    debug.configuration = DebugOnly;
    auto not_debug = debug;
    not_debug.configuration->negated = true;

    EXPECT_NE(debug, private_value("-O0"));
    EXPECT_NE(debug, not_debug);
}

TEST(ProjectModel, ValuesWithTheSameValueVisibilityBranchAndConfigurationAreEqual) {
    auto left = in_branch("-O0", 0, 1);
    left.configuration = DebugOnly;
    auto right = left;
    right.call = {.file = "other/CMakeLists.txt", .line = 12};

    EXPECT_EQ(left, right);
}

TEST(ProjectModel, TargetWithValuesInBranchesDiffersFromTheSameValuesWithoutBranch) {
    const auto app = conditional_project().find_target("app");
    ASSERT_TRUE(app.has_value());
    const TargetSettings unconditional{.compile_options = {private_value("/W4"), private_value("-Wall")}};

    EXPECT_EQ(app->chains, std::vector<ChainConditions>{(ChainConditions{Msvc, std::nullopt})});
    EXPECT_EQ(app->declared.compile_options.at(1).branch, (ChainBranch{.chain = 0, .branch = 1}));
    EXPECT_NE(app->declared, unconditional);
}

TEST(ProjectModel, DirectoryConditionsAreReturnedAsGiven) {
    const auto project = conditional_project();
    const auto& root = project.directories().at(0);
    const auto& tests = project.directories().at(1);

    EXPECT_FALSE(root.condition.has_value());
    EXPECT_TRUE(root.condition_editable);
    EXPECT_EQ(tests.condition, (BlockCondition{.option = OptionTerm{.name = "ENABLE_TESTS"}}));
    EXPECT_TRUE(tests.condition_editable);
}

TEST(ProjectModel, DefaultDirectoryHasNoConditionAndANonEditableOne) {
    const Directory directory{};

    EXPECT_FALSE(directory.condition.has_value());
    EXPECT_FALSE(directory.condition_editable);
}

TEST(ProjectModel, DeclaredOptionsAreReturnedAsGivenInTheirOrder) {
    const auto project = conditional_project();

    ASSERT_EQ(project.options().size(), 2U);
    EXPECT_EQ(project.options().at(0).name, "ENABLE_TESTS");
    EXPECT_FALSE(project.options().at(0).default_on);
    EXPECT_EQ(project.options().at(1), sanitizers_option());
}

TEST(ProjectModel, ProjectBuiltWithoutOptionsHasNone) {
    EXPECT_TRUE(make_project().options().empty());
}

TEST(ProjectModel, FindOptionByName) {
    const auto project = conditional_project();

    EXPECT_EQ(project.find_option("ENABLE_SANITIZERS"), std::optional<DeclaredOption>{sanitizers_option()});
    EXPECT_FALSE(project.find_option("ENABLE_DOCS").has_value());
    EXPECT_FALSE(project.find_option("enable_tests").has_value());
}

TEST(ProjectModel, CopiedPendingProjectKeepsChainsDirectoryConditionsAndOptions) {
    const PendingProject pending{.project = conditional_project(), .changed_directories = {"tests"}};
    const auto copy = pending;

    EXPECT_EQ(copy.project.find_target("app")->chains, conditional_project().find_target("app")->chains);
    EXPECT_EQ(copy.project.find_target("app")->declared, conditional_project().find_target("app")->declared);
    EXPECT_EQ(copy.project.directories().at(1).condition, conditional_project().directories().at(1).condition);
    EXPECT_EQ(copy.project.options(), conditional_project().options());
    EXPECT_TRUE(copy.changed_directories.contains("tests"));
}

TEST(ProjectModel, ProjectBuiltWithoutANameHasAnEmptyName) {
    EXPECT_EQ(make_project().name(), "");
}

TEST(ProjectModel, NameIsReturnedAsGiven) {
    const Project project{make_project().directories(), make_project().targets(), {}, "Demo"};

    EXPECT_EQ(project.name(), "Demo");
}

TEST(ProjectModel, DefaultTargetHasTheThreeAutoSwitchesOffAndInherited) {
    const Target target{};

    for (const auto which : {QtAuto::Moc, QtAuto::Uic, QtAuto::Rcc}) {
        EXPECT_FALSE(target.qt_auto.at(which).on);
        EXPECT_EQ(target.qt_auto.at(which).origin, AutoOrigin::Inherited);
        EXPECT_EQ(target.qt_auto.at(which).call, DeclaringCall{});
    }
}

TEST(ProjectModel, TargetWithAnotherAutomocValueDiffersFromTheDefault) {
    const Target target{.name = "app"};
    Target changed = target;
    changed.qt_auto.moc.on = true;

    EXPECT_EQ(target, Target{.name = "app"});
    EXPECT_EQ(changed, changed);
    EXPECT_NE(changed, target);
}

TEST(ProjectModel, TargetWithAWrittenAutomocDiffersFromTheInheritedOne) {
    const Target target{.name = "app"};
    Target written = target;
    written.qt_auto.at(QtAuto::Moc) = {.on = false,
                                      .origin = AutoOrigin::Written,
                                      .call = {.file = "CMakeLists.txt", .line = 3}};

    EXPECT_EQ(written.qt_auto.moc.origin, AutoOrigin::Written);
    EXPECT_EQ(written.qt_auto.moc.call.line, 3);
    EXPECT_NE(written, target);
}

TEST(ProjectModel, TargetWithAnotherAutouicOrAutorccDiffersFromTheDefault) {
    Target uic{};
    uic.qt_auto.uic.on = true;
    Target rcc{};
    rcc.qt_auto.rcc.origin = AutoOrigin::Written;

    EXPECT_NE(uic, Target{});
    EXPECT_NE(rcc, Target{});
}

TEST(ProjectModel, DefaultProjectHasTheThreeProjectSwitchesOff) {
    const Project project{};

    for (const auto which : {QtAuto::Moc, QtAuto::Uic, QtAuto::Rcc}) {
        EXPECT_FALSE(project.qt_auto().at(which).on);
        EXPECT_EQ(project.qt_auto().at(which).source, ProjectAutoSource::None);
    }
}

TEST(ProjectModel, ProjectBuiltWithAutouicFromStandardSetupGivesItBack) {
    const ProjectQtAuto qt_auto{.uic = {.on = true, .source = ProjectAutoSource::StandardProjectSetup}};
    const Project project{make_project().directories(), make_project().targets(), {}, {}, qt_auto};

    EXPECT_TRUE(project.qt_auto().uic.on);
    EXPECT_EQ(project.qt_auto().at(QtAuto::Uic).source, ProjectAutoSource::StandardProjectSetup);
    EXPECT_FALSE(project.qt_auto().moc.on);
    EXPECT_FALSE(project.qt_auto().rcc.on);
    EXPECT_EQ(project.targets().size(), 2U);
}

TEST(ProjectModel, ProjectsDifferOnceOneProjectSwitchChanges) {
    const ProjectQtAuto set_moc{.moc = {.on = true, .source = ProjectAutoSource::Set}};
    const Project project{make_project().directories(), make_project().targets(), {}, {}, set_moc};
    const Project copy = project;
    const Project from_setup{make_project().directories(), make_project().targets(), {}, {},
                             {.moc = {.on = true, .source = ProjectAutoSource::StandardProjectSetup}}};

    EXPECT_EQ(copy, project);
    EXPECT_NE(make_project(), project);
    EXPECT_NE(from_setup, project);
}

TEST(ProjectModel, TargetSettingsWithAResourceDifferFromTheSameWithout) {
    const TargetSettings without{.sources = {{.value = "main.cpp"}}};
    TargetSettings with = without;
    with.resources = {{.value = "a.png"}};

    EXPECT_EQ(with.resources.at(0).value, "a.png");
    EXPECT_EQ(with, with);
    EXPECT_NE(with, without);
}

TEST(ProjectModel, PendingProjectKeepsItsQtModulesAndWarnings) {
    PendingProject pending{};
    pending.qt_modules.push_back({.module = "Widgets", .add_to_vcpkg = true});
    pending.warnings.emplace_back("AUTOUIC was OFF on app: it is now ON");

    EXPECT_EQ(pending.qt_modules.at(0), (LinkedQtModule{.module = "Widgets", .add_to_vcpkg = true}));
    EXPECT_NE(pending.qt_modules.at(0), (LinkedQtModule{.module = "Widgets"}));
    EXPECT_EQ(pending.warnings.size(), 1U);
}

namespace {

// A project with an alias, a name, AUTOMOC ON and the options of conditional_project().
Project full_project() {
    const auto conditional = conditional_project();
    return Project{conditional.directories(),
                   conditional.targets(),
                   {{"Demo::app", "app"}},
                   "Demo",
                   {.moc = {.on = true, .source = ProjectAutoSource::Set}},
                   conditional.options()};
}

}  // namespace

TEST(ProjectModel, WithTargetsKeepsAliasesNameQtSwitchesAndOptions) {
    const auto project = full_project();

    const auto rebuilt = project.with_targets({Directory{.source_path = "."}}, {});

    EXPECT_TRUE(rebuilt.targets().empty());
    EXPECT_EQ(rebuilt.directories().size(), 1U);
    EXPECT_EQ(rebuilt.aliases(), project.aliases());
    EXPECT_EQ(rebuilt.name(), "Demo");
    EXPECT_EQ(rebuilt.qt_auto(), project.qt_auto());
    EXPECT_EQ(rebuilt.options(), project.options());
}

TEST(ProjectModel, WithAliasesQtAutoAndOptionsReplaceOnlyTheirPart) {
    const auto project = full_project();

    const auto aliased = project.with_aliases({{"Other::app", "app"}});
    const auto switched = project.with_qt_auto({});
    const auto optionless = project.with_options({});

    EXPECT_EQ(aliased.aliases(), (Project::Aliases{{"Other::app", "app"}}));
    EXPECT_EQ(aliased.with_aliases(project.aliases()), project);
    EXPECT_FALSE(switched.qt_auto().moc.on);
    EXPECT_EQ(switched.with_qt_auto(project.qt_auto()), project);
    EXPECT_TRUE(optionless.options().empty());
    EXPECT_EQ(optionless.with_options(project.options()), project);
}
