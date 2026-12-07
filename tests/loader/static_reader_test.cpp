#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include "loader/file_fetcher.h"
#include "loader/project_source.h"
#include "loader/static_reader.h"
#include "model/project.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using model::TargetType;
using namespace static_reader_test;

void expect_demo_project(const StaticProject& result) {
    const auto& directories = result.project.directories();
    ASSERT_EQ(directories.size(), 2u);
    EXPECT_EQ(directories[0].source_path, ".");
    EXPECT_EQ(directories[1].source_path, "core");
    EXPECT_EQ(directories[1].parent, std::optional<std::size_t>{0});
    EXPECT_EQ(directories[0].subdirectories, std::vector<std::size_t>{1});
    EXPECT_EQ(target(result.project, "app").type, TargetType::Executable);
    EXPECT_FALSE(target(result.project, "app").conditional);
    EXPECT_EQ(target(result.project, "core").type, TargetType::StaticLibrary);
    EXPECT_EQ(target(result.project, "core").directory, 1u);
    EXPECT_EQ(target(result.project, "core").definition_file, "core/CMakeLists.txt");
    EXPECT_TRUE(target(result.project, "win").conditional);
    EXPECT_TRUE(target(result.project, "Qt6::Widgets").external);
    EXPECT_EQ(target(result.project, "app").dependencies, (std::vector<std::string>{"core", "Qt6::Widgets"}));
    ASSERT_EQ(result.variables.size(), 1u);
    EXPECT_EQ(result.variables[0].name, "WITH_GUI");
    EXPECT_EQ(result.variables[0].type, "BOOL");
    EXPECT_EQ(result.variables[0].value, "ON");
}

TEST(StaticReader, ReadsTheDemoProject) {
    const auto result = read(DemoFiles);

    expect_demo_project(result);
    EXPECT_TRUE(result.missing_files.empty());
}

TEST(StaticReader, MissingSubdirectoryIsListedAndTheProjectStillRead) {
    auto files = DemoFiles;
    files.at("CMakeLists.txt") += "add_subdirectory(gone)\n";

    const auto result = read(files);

    expect_demo_project(result);
    ASSERT_EQ(result.missing_files.size(), 1u);
    EXPECT_EQ(result.missing_files[0].path, "gone/CMakeLists.txt");
    EXPECT_EQ(result.missing_files[0].error, "No file gone/CMakeLists.txt");
}

TEST(StaticReader, MissingIncludeIsListed) {
    const auto result = read({{"CMakeLists.txt", "include(cmake/gone.cmake)\nadd_library(core)\n"}});

    EXPECT_TRUE(has_target(result, "core"));
    ASSERT_EQ(result.missing_files.size(), 1u);
    EXPECT_EQ(result.missing_files[0].path, "cmake/gone.cmake");
}

TEST(StaticReader, MissingRootGivesAnErrorThatNamesIt) {
    const auto result = read_project_statically(memory_reader({}));

    ASSERT_FALSE(result.has_value());
    EXPECT_NE(result.error().find("CMakeLists.txt"), std::string::npos) << result.error();
}

TEST(StaticReader, SubdirectoryHoldsItsTargetsAndCannotChangeTheParent) {
    const auto result = read({{"CMakeLists.txt", "set(NAME root)\nadd_subdirectory(lib)\nadd_library(${NAME})\n"},
                              {"lib/CMakeLists.txt", "add_library(${NAME}_lib)\nset(NAME lib)\n"}});

    EXPECT_EQ(target(result.project, "root_lib").directory, 1u);
    EXPECT_EQ(target(result.project, "root_lib").definition_line, 1);
    EXPECT_EQ(target(result.project, "root").directory, 0u);
    EXPECT_EQ(result.project.directories().at(0).targets, std::vector<std::string>{"root"});
    EXPECT_EQ(result.project.directories().at(1).targets, std::vector<std::string>{"root_lib"});
}

TEST(StaticReader, IncludeReadsTheFileInTheSameScope) {
    const auto result = read({{"CMakeLists.txt", "add_subdirectory(lib)\ninclude(cmake/w.cmake)\nadd_library(${W})\n"},
                              {"cmake/w.cmake", "set(W from_root)\n"},
                              {"lib/CMakeLists.txt", "include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/w.cmake)\n"
                                                     "add_library(${W})\n"},
                              {"lib/cmake/w.cmake", "set(W from_lib)\n"}});

    EXPECT_TRUE(has_target(result, "from_root"));
    EXPECT_TRUE(has_target(result, "from_lib"));
    EXPECT_TRUE(result.missing_files.empty());
}

TEST(StaticReader, IncludeOfAModuleReadsNothing) {
    const auto result = read({{"CMakeLists.txt", "include(CTest)\ninclude(GNUInstallDirs)\nadd_library(core)\n"}});

    EXPECT_TRUE(has_target(result, "core"));
    EXPECT_TRUE(result.missing_files.empty());
    EXPECT_EQ(result.texts.size(), 1u);
}

TEST(StaticReader, ReaderSetsTheProjectVariables) {
    const auto result = read({{"CMakeLists.txt", "project(demo)\nadd_library(${PROJECT_NAME}_core)\n"
                                                 "add_library(${CMAKE_PROJECT_NAME}_x)\nadd_subdirectory(lib)\n"},
                              {"lib/CMakeLists.txt",
                               "if(CMAKE_CURRENT_SOURCE_DIR STREQUAL \"${CMAKE_SOURCE_DIR}/lib\" AND "
                               "CMAKE_CURRENT_LIST_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND "
                               "PROJECT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)\n"
                               "  add_library(paths_known)\nendif()\n"}});

    EXPECT_TRUE(has_target(result, "demo_core"));
    EXPECT_TRUE(has_target(result, "demo_x"));
    EXPECT_TRUE(has_target(result, "paths_known"));
    EXPECT_FALSE(target(result.project, "paths_known").conditional);
}

TEST(StaticReader, VariablesChangeLaterConditions) {
    const auto result = read({{"CMakeLists.txt",
                               "set(A ON)\nif(A)\n add_library(set_on)\nendif()\n"
                               "option(B \"\" OFF)\nif(B)\n add_library(option_off)\nendif()\n"
                               "set(L x)\nlist(APPEND L y)\nif(L STREQUAL \"x;y\")\n add_library(listed)\nendif()\n"}});

    EXPECT_TRUE(has_target(result, "set_on"));
    EXPECT_FALSE(target(result.project, "set_on").conditional);
    EXPECT_FALSE(has_target(result, "option_off"));
    EXPECT_TRUE(has_target(result, "listed"));
}

TEST(StaticReader, OnlyTheTrueBranchIsRead) {
    const auto result = read({{"CMakeLists.txt",
                               "set(K 2)\n"
                               "if(K EQUAL 1)\n add_library(one)\n"
                               "elseif(K EQUAL 2)\n add_library(two)\n if(FALSE)\n  add_library(nested)\n endif()\n"
                               "elseif(TRUE)\n add_library(three)\n"
                               "else()\n add_library(other)\nendif()\n"
                               "if(OFF)\n add_library(off)\nelse()\n add_library(fallback)\nendif()\n"}});

    EXPECT_FALSE(has_target(result, "one"));
    EXPECT_TRUE(has_target(result, "two"));
    EXPECT_FALSE(has_target(result, "nested"));
    EXPECT_FALSE(has_target(result, "three"));
    EXPECT_FALSE(has_target(result, "other"));
    EXPECT_FALSE(has_target(result, "off"));
    EXPECT_TRUE(has_target(result, "fallback"));
    EXPECT_FALSE(target(result.project, "fallback").conditional);
}

TEST(StaticReader, UndecidedConditionReadsItsBranchAndTheFollowingOnesAsConditional) {
    const auto result = read({{"CMakeLists.txt",
                               "if(FALSE)\n add_library(no)\n"
                               "elseif(WIN32)\n add_library(win)\n add_subdirectory(lib)\n"
                               "elseif(APPLE)\n add_library(mac)\n"
                               "else()\n add_library(other)\nendif()\n"
                               "add_library(after)\n"},
                              {"lib/CMakeLists.txt", "add_library(lib)\n"}});

    EXPECT_FALSE(has_target(result, "no"));
    for (const auto* name : {"win", "lib", "mac", "other"}) {
        EXPECT_TRUE(target(result.project, name).conditional) << name;
    }
    EXPECT_FALSE(target(result.project, "after").conditional);
}

TEST(StaticReader, BlockBodiesAreSkippedAndProjectFunctionsDoNothing) {
    const auto result = read({{"CMakeLists.txt",
                               "function(make_lib)\n add_library(in_function)\n endfunction()\n"
                               "macro(make_macro)\n add_library(in_macro)\nendmacro()\n"
                               "foreach(x a b)\n add_library(in_foreach_${x})\n"
                               " foreach(y c)\n endforeach()\n add_library(after_nested)\nendforeach()\n"
                               "while(TRUE)\n add_library(in_while)\nendwhile()\n"
                               "make_lib()\nmake_macro()\nadd_library(core)\n"}});

    ASSERT_EQ(result.project.targets().size(), 1u);
    EXPECT_EQ(result.project.targets().front().name, "core");
}

TEST(StaticReader, CacheEntriesInReadingOrderAcrossFiles) {
    const auto result = read({{"CMakeLists.txt", "set(X 1)\nset(A a CACHE PATH \"A path\")\nadd_subdirectory(lib)\n"
                                                 "option(C \"C help\" ON)\n"},
                              {"lib/CMakeLists.txt", "option(B \"B help\")\n"}});

    ASSERT_EQ(result.variables.size(), 3u);
    EXPECT_EQ(result.variables[0].name, "A");
    EXPECT_EQ(result.variables[0].type, "PATH");
    EXPECT_EQ(result.variables[1].name, "B");
    EXPECT_EQ(result.variables[1].value, "OFF");
    EXPECT_EQ(result.variables[2].name, "C");
}

TEST(StaticReader, TextOfEachFileReadIsReturnedUnderItsPath) {
    const Files files{{"CMakeLists.txt", "add_subdirectory(lib)\ninclude(cmake/w.cmake)\n"},
                      {"lib/CMakeLists.txt", "add_library(lib)\n"},
                      {"cmake/w.cmake", "# warnings\n"},
                      {"unused/CMakeLists.txt", "add_library(unused)\n"}};

    const auto result = read(files);

    EXPECT_EQ(result.texts, (std::map<std::string, std::string, std::less<>>{
                                {"CMakeLists.txt", files.at("CMakeLists.txt")},
                                {"lib/CMakeLists.txt", files.at("lib/CMakeLists.txt")},
                                {"cmake/w.cmake", files.at("cmake/w.cmake")}}));
}

TEST(StaticProjectSource, LoadGivesTheStaticReaderResultReadOnlyWithoutBuildFolder) {
    auto files = DemoFiles;
    files.at("CMakeLists.txt") += "add_subdirectory(gone)\n";
    const StaticProjectSource source{memory_reader(files)};
    const ProjectSource& interface = source;

    const auto loaded = interface.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    const auto expected = read(files);
    EXPECT_EQ(loaded->project.targets().size(), expected.project.targets().size());
    for (const auto& expected_target : expected.project.targets()) {
        const auto found = target(loaded->project, expected_target.name);
        EXPECT_EQ(found.dependencies, expected_target.dependencies);
        EXPECT_EQ(found.conditional, expected_target.conditional);
    }
    EXPECT_EQ(loaded->project.directories().size(), expected.project.directories().size());
    ASSERT_EQ(loaded->variables.size(), 1u);
    EXPECT_EQ(loaded->variables[0].name, "WITH_GUI");
    EXPECT_EQ(loaded->texts, expected.texts);
    EXPECT_EQ(loaded->missing_files, expected.missing_files);
    EXPECT_FALSE(loaded->build_folder.has_value());
    EXPECT_TRUE(loaded->read_only);
}

TEST(StaticProjectSource, MissingRootGivesAnError) {
    const StaticProjectSource source{memory_reader({})};

    const auto loaded = source.load();

    ASSERT_FALSE(loaded.has_value());
    EXPECT_NE(loaded.error().message.find("CMakeLists.txt"), std::string::npos) << loaded.error().message;
}


TEST(StaticReader, ProjectHasTheAliasesOfItsTargets) {
    const auto result = read({{"CMakeLists.txt", "add_subdirectory(core)\nadd_executable(app main.cpp)\n"
                                                 "add_executable(demo::app ALIAS app)\n"},
                              {"core/CMakeLists.txt", "add_library(core)\nadd_library(demo::core ALIAS core)\n"}});

    EXPECT_EQ(result.project.aliases(),
              (model::Project::Aliases{{"demo::app", "app"}, {"demo::core", "core"}}));
}

TEST(StaticReader, TargetDefinedInBothBranchesDeclaresTheSourcesOfEachDefinition) {
    const auto result = read({{"CMakeLists.txt", "if(CMAKE_CXX_COMPILER_ID STREQUAL \"MSVC\")\n"
                                                 "  add_executable(tool msvc.cpp)\n"
                                                 "  target_compile_definitions(tool PRIVATE MSVC_BRANCH)\n"
                                                 "else()\n"
                                                 "  add_executable(tool main.cpp)\n"
                                                 "  target_compile_definitions(tool PRIVATE GNU_BRANCH)\n"
                                                 "endif()\n"}});

    const auto& tool = target(result.project, "tool");
    using model::SettingValue;
    using model::Visibility;
    EXPECT_EQ(tool.declared.sources, (std::vector<SettingValue>{{.value = "msvc.cpp", .visibility = Visibility::Private},
                                                                {.value = "main.cpp", .visibility = Visibility::Private}}));
    EXPECT_EQ(tool.declared.compile_definitions,
              (std::vector<SettingValue>{{.value = "MSVC_BRANCH", .visibility = Visibility::Private},
                                         {.value = "GNU_BRANCH", .visibility = Visibility::Private}}));
    EXPECT_EQ(tool.definition_line, 2);
    EXPECT_EQ(result.project.targets().size(), 1u);
}

TEST(StaticProjectSource, ReadOnlyProjectHasDeclaredAndNoEffectiveSettings) {
    const StaticProjectSource source{memory_reader(
        {{"CMakeLists.txt", "add_executable(app main.cpp)\ntarget_compile_definitions(app PRIVATE A=1)\n"
                            "add_library(core)\n"}})};

    const auto loaded = source.load();

    ASSERT_TRUE(loaded.has_value()) << loaded.error().message;
    EXPECT_EQ(target(loaded->project, "app").declared.compile_definitions,
              (std::vector<model::SettingValue>{{.value = "A=1", .visibility = model::Visibility::Private}}));
    ASSERT_FALSE(loaded->project.targets().empty());
    for (const auto& each : loaded->project.targets()) {
        EXPECT_FALSE(each.effective.has_value()) << each.name;
    }
}

}  // namespace
}  // namespace agentic_cmake::loader
