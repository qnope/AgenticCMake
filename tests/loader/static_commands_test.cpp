#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/command_parser.h"
#include "loader/static_commands.h"
#include "model/project.h"

namespace agentic_cmake::loader {
namespace {

using model::TargetType;

// A root scope and an empty read state, on which `text` is run command by command.
struct Commands {
    Scope scope{.variables = {}, .directory = 0, .directory_path = ".", .list_file = "CMakeLists.txt"};
    ReadState state{.directories = {model::Directory{.source_path = "."}}};

    explicit Commands(std::string_view text, cmake::Variables variables = {}) {
        scope.variables = std::move(variables);
        for (const auto& call : cmake::parse_commands(text)) {
            run_command(call, scope, state);
        }
    }

    [[nodiscard]] std::string variable(const std::string& name) const {
        const auto found = scope.variables.find(name);
        return found == scope.variables.end() ? "<unset>" : found->second;
    }

    [[nodiscard]] model::Project project() const { return build_project(state); }
};

model::Target target(const model::Project& project, const std::string& name) {
    const auto found = project.find_target(name);
    EXPECT_TRUE(found.has_value()) << name;
    return found.value_or(model::Target{});
}

TEST(StaticCommands, SetGivesTheVariableItsValueAsAList) {
    const Commands run{"set(A x)\nset(B ${A} y)\nset(C \"q r\")\nset(D)\n", {{"D", "old"}}};

    EXPECT_EQ(run.variable("A"), "x");
    EXPECT_EQ(run.variable("B"), "x;y");
    EXPECT_EQ(run.variable("C"), "q r");
    EXPECT_EQ(run.variable("D"), "<unset>");
}

TEST(StaticCommands, SetToTheParentScopeLeavesTheCurrentScope) {
    const Commands run{"set(A x PARENT_SCOPE)\n"};

    EXPECT_EQ(run.variable("A"), "<unset>");
}

TEST(StaticCommands, UnsetRemovesTheVariable) {
    const Commands run{"set(A x)\nunset(A)\n"};

    EXPECT_EQ(run.variable("A"), "<unset>");
}

TEST(StaticCommands, UnsetCacheKeepsTheNormalVariable) {
    const Commands run{"set(B y)\nunset(B CACHE)\nset(C x CACHE STRING \"\")\nset(C y)\nunset(C CACHE)\n"};

    EXPECT_EQ(run.variable("B"), "y");
    EXPECT_EQ(run.variable("C"), "y");
}

TEST(StaticCommands, UnsetCacheRemovesACacheOnlyVariable) {
    const Commands run{"set(D z CACHE STRING \"\")\nunset(D CACHE)\n"};

    EXPECT_EQ(run.variable("D"), "<unset>");
}

TEST(StaticCommands, UnsetToTheParentScopeLeavesTheCurrentScopeAndSharesTheName) {
    const Commands run{"set(A x)\nunset(A PARENT_SCOPE)\n"};

    EXPECT_EQ(run.variable("A"), "x");
    EXPECT_TRUE(run.state.shared_names.contains("A"));
}

TEST(StaticCommands, OptionSetsItsValueOffByDefault) {
    const Commands run{"option(WITH_GUI \"Build the GUI\" ON)\noption(WITH_DOCS \"Docs\")\n"};

    EXPECT_EQ(run.variable("WITH_GUI"), "ON");
    EXPECT_EQ(run.variable("WITH_DOCS"), "OFF");
}

TEST(StaticCommands, ListAppendPrependAndRemoveItem) {
    const Commands run{"set(L b c)\nlist(APPEND L d e)\nlist(PREPEND L a)\nlist(REMOVE_ITEM L c e)\n"
                  "list(APPEND NEW x)\n"};

    EXPECT_EQ(run.variable("L"), "a;b;d");
    EXPECT_EQ(run.variable("NEW"), "x");
}

TEST(StaticCommands, ProjectSetsItsNameAndSourceFolder) {
    const Commands run{"project(demo LANGUAGES CXX)\nproject(inner)\n", {{"CMAKE_CURRENT_SOURCE_DIR", "/root"}}};

    EXPECT_EQ(run.variable("PROJECT_NAME"), "inner");
    EXPECT_EQ(run.variable("CMAKE_PROJECT_NAME"), "demo");
    EXPECT_EQ(run.variable("PROJECT_SOURCE_DIR"), "/root");
}

TEST(StaticCommands, OptionAndCacheSetGiveEntriesInReadingOrder) {
    const Commands run{"set(PLAIN x)\noption(WITH_GUI \"Build the GUI\" ON)\n"
                  "set(LEVEL 3 CACHE STRING \"The level\")\nset(LEVEL 4 CACHE STRING \"Again\")\n"};

    ASSERT_EQ(run.state.entries.size(), 2u);
    EXPECT_EQ(run.state.entries[0].name, "WITH_GUI");
    EXPECT_EQ(run.state.entries[0].type, "BOOL");
    EXPECT_EQ(run.state.entries[0].value, "ON");
    EXPECT_EQ(run.state.entries[0].help, "Build the GUI");
    EXPECT_EQ(run.state.entries[1].name, "LEVEL");
    EXPECT_EQ(run.state.entries[1].type, "STRING");
    EXPECT_EQ(run.state.entries[1].value, "3");
    EXPECT_EQ(run.state.entries[1].help, "The level");
    EXPECT_EQ(run.variable("LEVEL"), "3");
}

TEST(StaticCommands, ForcedCacheSetReplacesTheCacheValueAndItsEntry) {
    const Commands run{"set(C a CACHE STRING \"\")\nset(C b CACHE STRING \"\" FORCE)\n"
                       "set(N n)\nset(N m CACHE STRING \"\" FORCE)\n"};

    EXPECT_EQ(run.variable("C"), "b");
    EXPECT_EQ(run.variable("N"), "n");
    ASSERT_EQ(run.state.entries.size(), 2u);
    EXPECT_EQ(run.state.entries[0].value, "b");
    EXPECT_EQ(run.state.entries[1].value, "m");
}

TEST(StaticCommands, InternalCacheSetGivesNoEntryButSetsTheVariable) {
    const Commands run{"set(DIR x CACHE INTERNAL \"\")\nset(LEVEL 3 CACHE STRING \"The level\")\n"};

    ASSERT_EQ(run.state.entries.size(), 1u);
    EXPECT_EQ(run.state.entries[0].name, "LEVEL");
    EXPECT_EQ(run.variable("DIR"), "x");
}

TEST(StaticCommands, NamesSetInTheScopeAreKeptApartFromCacheAndParentScopeNames) {
    const Commands run{"set(A x)\nunset(A)\nlist(APPEND L y)\nproject(demo)\nset(C 1 CACHE STRING \"\")\n"
                       "option(O \"\")\nset(P 1 PARENT_SCOPE)\nset(E)\n"};

    for (const auto* name : {"A", "L", "PROJECT_NAME", "demo_SOURCE_DIR"}) {
        EXPECT_TRUE(run.state.scoped_names.contains(name)) << name;
    }
    for (const auto* name : {"C", "O", "P"}) {
        EXPECT_TRUE(run.state.shared_names.contains(name)) << name;
        EXPECT_FALSE(run.state.scoped_names.contains(name)) << name;
    }
}

TEST(StaticCommands, AddCallsGiveTargetsOfTheirTypeWithFileAndLine) {
    const Commands run{"add_executable(app main.cpp)\n"
                  "add_library(st STATIC a.cpp)\nadd_library(sh SHARED a.cpp)\nadd_library(mo MODULE a.cpp)\n"
                  "add_library(ob OBJECT a.cpp)\nadd_library(in INTERFACE)\nadd_library(none a.cpp)\n"
                  "add_custom_target(docs COMMAND doxygen)\n"};
    const auto project = run.project();

    const std::vector<std::pair<std::string, TargetType>> expected{
        {"app", TargetType::Executable},       {"st", TargetType::StaticLibrary},
        {"sh", TargetType::SharedLibrary},     {"mo", TargetType::ModuleLibrary},
        {"ob", TargetType::ObjectLibrary},     {"in", TargetType::InterfaceLibrary},
        {"none", TargetType::StaticLibrary},   {"docs", TargetType::Utility}};
    ASSERT_EQ(project.targets().size(), expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const auto& found = target(project, expected[index].first);
        EXPECT_EQ(found.type, expected[index].second) << found.name;
        EXPECT_EQ(found.definition_file, "CMakeLists.txt") << found.name;
        EXPECT_EQ(found.definition_line, static_cast<int>(index) + 1) << found.name;
        EXPECT_FALSE(found.conditional) << found.name;
        EXPECT_FALSE(found.external) << found.name;
    }
    EXPECT_EQ(project.directories().at(0).targets.size(), expected.size());
}

TEST(StaticCommands, TargetOfAConditionalScopeIsConditional) {
    Commands run{""};
    run.scope.conditional = true;
    run_command(cmake::parse_commands("add_library(win w.cpp)").front(), run.scope, run.state);

    EXPECT_TRUE(target(run.project(), "win").conditional);
}

TEST(StaticCommands, LinkSkipsKeywordsAndGeneratorExpressions) {
    const Commands run{"add_library(core)\nadd_executable(app)\n"
                  "target_link_libraries(app PUBLIC core PRIVATE $<$<CONFIG:Debug>:dbg> INTERFACE core)\n"};

    EXPECT_EQ(target(run.project(), "app").dependencies, std::vector<std::string>{"core"});
}

TEST(StaticCommands, LinkToANameThatIsNoTargetGivesOneExternalUtilityTarget) {
    const Commands run{"add_executable(app)\nadd_executable(tool)\n"
                  "target_link_libraries(app PRIVATE Foo::Foo m)\ntarget_link_libraries(tool m)\n"};
    const auto project = run.project();

    EXPECT_EQ(target(project, "app").dependencies, (std::vector<std::string>{"Foo::Foo", "m"}));
    EXPECT_EQ(target(project, "Foo::Foo").type, TargetType::Utility);
    EXPECT_TRUE(target(project, "Foo::Foo").external);
    EXPECT_TRUE(target(project, "m").external);
    EXPECT_EQ(std::ranges::count(project.targets(), std::string{"m"}, &model::Target::name), 1);
}

TEST(StaticCommands, ImportedLibraryIsAnExternalTarget) {
    const Commands run{"add_library(zlib::zlib SHARED IMPORTED)\nadd_executable(app)\n"
                  "target_link_libraries(app zlib::zlib)\n"};
    const auto project = run.project();

    EXPECT_TRUE(target(project, "zlib::zlib").external);
    EXPECT_EQ(target(project, "app").dependencies, std::vector<std::string>{"zlib::zlib"});
}

TEST(StaticCommands, LinkToAnAliasIsADependencyOnTheAliasedTarget) {
    const Commands run{"add_executable(app)\ntarget_link_libraries(app PRIVATE demo::core)\n"
                  "add_library(core)\nadd_library(demo::core ALIAS core)\n"};
    const auto project = run.project();

    EXPECT_EQ(target(project, "app").dependencies, std::vector<std::string>{"core"});
    EXPECT_FALSE(project.find_target("demo::core").has_value());
}

TEST(StaticCommands, SecondDefinitionOfATargetIsIgnored) {
    const Commands run{"add_library(x a.cpp)\nadd_executable(x b.cpp)\n"};
    const auto project = run.project();

    ASSERT_EQ(project.targets().size(), 1u);
    EXPECT_EQ(project.targets().front().type, TargetType::StaticLibrary);
}

}  // namespace
}  // namespace agentic_cmake::loader
