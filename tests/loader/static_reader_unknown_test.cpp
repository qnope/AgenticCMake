#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "loader/static_reader.h"
#include "static_reader_test_helpers.h"

// A value computed from an unknown variable (never set by the files, or changed by an undecided
// branch) is unknown wherever it is stored: conditions on it are undecided.
namespace agentic_cmake::loader {
namespace {

using namespace static_reader_test;

std::string entry_value(const StaticProject& result, const std::string& name) {
    const auto found = std::ranges::find(result.variables, name, &cmake::CacheEntry::name);
    EXPECT_NE(found, result.variables.end()) << name;
    return found == result.variables.end() ? std::string{} : found->value;
}

TEST(StaticReaderUnknown, OptionAndCacheDefaultFromAnUnknownVariableAreUnknown) {
    const auto result = read({{"CMakeLists.txt",
                               "set(X OFF)\nif(WIN32)\n set(X ON)\nendif()\n"
                               "option(OPT_FROM_X \"from X\" ${X})\n"
                               "if(OPT_FROM_X)\n add_custom_target(opt_from_x)\nendif()\n"
                               "set(Y_FROM_X ${X} CACHE BOOL \"Y from X\")\n"
                               "if(Y_FROM_X)\n add_custom_target(y_from_x)\nendif()\n"}});

    EXPECT_TRUE(target(result.project, "opt_from_x").conditional);
    EXPECT_TRUE(target(result.project, "y_from_x").conditional);
    EXPECT_EQ(entry_value(result, "OPT_FROM_X"), "${X}");
    EXPECT_EQ(entry_value(result, "Y_FROM_X"), "${X}");
}

TEST(StaticReaderUnknown, ForcedCacheSetOfAnUnknownValueMakesTheVariableUnknown) {
    const auto result = read({{"CMakeLists.txt",
                               "option(F \"\" ON)\nset(F ${WIN32} CACHE BOOL \"\" FORCE)\n"
                               "if(F)\n add_custom_target(f)\nendif()\n"}});

    EXPECT_TRUE(target(result.project, "f").conditional);
    EXPECT_EQ(entry_value(result, "F"), "${WIN32}");
}

TEST(StaticReaderUnknown, SetAndListOfAnUnknownValueAreUnknown) {
    const auto result = read({{"CMakeLists.txt",
                               "set(A ${WIN32})\nif(A)\n add_custom_target(a)\nendif()\n"
                               "set(Q \"q${NEVER_SET}\")\nif(Q STREQUAL \"q\")\n add_custom_target(q)\nendif()\n"
                               "set(L x)\nlist(APPEND L ${WIN32})\n"
                               "if(L STREQUAL \"x\")\n add_custom_target(l)\nendif()\n"}});

    EXPECT_TRUE(target(result.project, "a").conditional);
    EXPECT_TRUE(target(result.project, "q").conditional);
    EXPECT_TRUE(target(result.project, "l").conditional);
}

TEST(StaticReaderUnknown, ParentScopeSetOfAnUnknownValueIsUnknownInTheParent) {
    const auto result = read({{"CMakeLists.txt",
                               "set(P 0)\nadd_subdirectory(sub)\nif(P)\n add_custom_target(p)\nendif()\n"},
                              {"sub/CMakeLists.txt", "set(P ${WIN32} PARENT_SCOPE)\n"}});

    EXPECT_TRUE(target(result.project, "p").conditional);
}

TEST(StaticReaderUnknown, ValueOfAKnownUndefinedVariableIsKnown) {
    const auto result = read({{"CMakeLists.txt",
                               "set(S 1)\nunset(S)\nset(B \"${S}\")\n"
                               "if(B)\n add_custom_target(b)\nelse()\n add_custom_target(not_b)\nendif()\n"
                               "set(C a)\nset(D ${C})\n"
                               "if(D STREQUAL \"a\")\n add_custom_target(d)\nendif()\n"}});

    EXPECT_FALSE(has_target(result, "b"));
    EXPECT_FALSE(target(result.project, "not_b").conditional);
    EXPECT_FALSE(target(result.project, "d").conditional);
}

TEST(StaticReaderUnknown, UnsetOfAnUnknownVariableLeavesItUndefined) {
    const auto result = read({{"CMakeLists.txt",
                               "if(WIN32)\n set(Z 1)\nendif()\nunset(Z)\n"
                               "if(DEFINED Z)\n add_custom_target(z)\nendif()\n"}});

    EXPECT_FALSE(has_target(result, "z"));
}

// `if(WIN32) set(NAME value) endif()` gives NAME a value that cannot be decided without cmake.
std::string undecided(const std::string& name, const std::string& value, const std::string& win32_value) {
    return "set(" + name + " " + value + ")\nif(WIN32)\n set(" + name + " " + win32_value + ")\nendif()\n";
}

TEST(StaticReaderUnknown, TargetNamedFromAnUnknownValueKeepsItsRawNameAndIsConditional) {
    const auto result = read({{"CMakeLists.txt", undecided("NAME", "lin", "win") +
                                                     "add_custom_target(named_${NAME})\n"
                                                     "add_executable(exe_${NAME} main.cpp)\n"}});

    EXPECT_FALSE(has_target(result, "named_"));
    EXPECT_TRUE(target(result.project, "named_${NAME}").conditional);
    EXPECT_EQ(target(result.project, "exe_${NAME}").type, model::TargetType::Executable);
    EXPECT_TRUE(target(result.project, "exe_${NAME}").conditional);
}

TEST(StaticReaderUnknown, LibraryTypedFromAnUnknownValueHasTheDefaultTypeAndIsConditional) {
    const auto result = read({{"CMakeLists.txt", undecided("KIND", "STATIC", "SHARED") +
                                                     "add_library(k ${KIND} k.c)\n"
                                                     "add_executable(app ${KIND} main.c)\n"}});

    EXPECT_EQ(target(result.project, "k").type, model::TargetType::StaticLibrary);
    EXPECT_TRUE(target(result.project, "k").conditional);
    EXPECT_FALSE(target(result.project, "app").conditional);
}

TEST(StaticReaderUnknown, LinkItemFromAnUnknownValueIsAConditionalExternalTarget) {
    const auto result = read({{"CMakeLists.txt", undecided("LIB", "core", "core_win") +
                                                     "add_library(core INTERFACE)\nadd_library(app INTERFACE)\n"
                                                     "target_link_libraries(app INTERFACE ${LIB} core)\n"
                                                     "add_library(alias ALIAS ${LIB})\nadd_executable(exe)\n"
                                                     "target_link_libraries(exe alias)\n"}});

    EXPECT_EQ(target(result.project, "app").dependencies, (std::vector<std::string>{"${LIB}", "core"}));
    EXPECT_EQ(target(result.project, "exe").dependencies, std::vector<std::string>{"${LIB}"});
    const auto external = target(result.project, "${LIB}");
    EXPECT_TRUE(external.external);
    EXPECT_TRUE(external.conditional);
    EXPECT_FALSE(target(result.project, "core").conditional);
}

TEST(StaticReaderUnknown, SubdirectoryOrIncludePathFromAnUnknownValueIsListedAsMissing) {
    const auto result = read({{"CMakeLists.txt", undecided("SD", "sub2", "winsub") + undecided("INC", "a.cmake", "b.cmake") +
                                                     "add_subdirectory(${SD})\ninclude(${INC})\n"},
                              {"sub2/CMakeLists.txt", "add_custom_target(in_sub2)\n"},
                              {"a.cmake", "add_custom_target(from_a)\n"}});

    EXPECT_FALSE(has_target(result, "in_sub2"));
    EXPECT_FALSE(has_target(result, "from_a"));
    ASSERT_EQ(result.missing_files.size(), 2u);
    EXPECT_EQ(result.missing_files[0].path, "${SD}/CMakeLists.txt");
    EXPECT_EQ(result.missing_files[1].path, "${INC}");
    for (const auto& missing : result.missing_files) {
        EXPECT_TRUE(missing.error.contains("cannot be decided without cmake")) << missing.error;
    }
}

TEST(StaticReaderUnknown, TargetsNamedFromAnUnknownValueInTwoDirectoriesStayTwoWithTheirOwnLinks) {
    const auto sub = [](const std::string& extra) {
        return "get_filename_component(NAME ${CMAKE_CURRENT_SOURCE_DIR} NAME)\n"
               "add_library(${NAME} STATIC x.c)\n"
               "target_link_libraries(${NAME} PRIVATE common" + extra + ")\n";
    };
    const auto result = read({{"CMakeLists.txt", "add_subdirectory(common)\nadd_subdirectory(a)\nadd_subdirectory(b)\n"},
                              {"common/CMakeLists.txt", "add_library(common STATIC c.c)\n"},
                              {"a/CMakeLists.txt", sub("")},
                              {"b/CMakeLists.txt", sub(" ${CMAKE_DL_LIBS}")}});

    const auto in_a = target(result.project, "${NAME} (a)");
    const auto in_b = target(result.project, "${NAME} (b)");
    EXPECT_TRUE(in_a.conditional);
    EXPECT_TRUE(in_b.conditional);
    EXPECT_EQ(result.project.directories().at(in_a.directory).source_path, "a");
    EXPECT_EQ(result.project.directories().at(in_b.directory).source_path, "b");
    EXPECT_EQ(result.project.directories().at(in_b.directory).targets, std::vector<std::string>{"${NAME} (b)"});
    EXPECT_EQ(in_a.dependencies, std::vector<std::string>{"common"});
    EXPECT_EQ(in_b.dependencies, (std::vector<std::string>{"common", "${CMAKE_DL_LIBS}"}));
}

TEST(StaticReaderUnknown, TwoTargetsNamedFromTheSameUnknownValueInOneDirectoryStayTwo) {
    const auto result = read({{"CMakeLists.txt", "add_library(${NAME} STATIC x.c)\nadd_executable(${NAME} main.c)\n"
                                                 "target_link_libraries(${NAME} PRIVATE core)\n"}});

    EXPECT_EQ(target(result.project, "${NAME}").type, model::TargetType::StaticLibrary);
    const auto second = target(result.project, "${NAME} (.:2)");
    EXPECT_EQ(second.type, model::TargetType::Executable);
    EXPECT_EQ(second.definition_line, 2);
    EXPECT_EQ(second.dependencies, std::vector<std::string>{"core"});
    EXPECT_TRUE(target(result.project, "${NAME}").dependencies.empty());
}

TEST(StaticReaderUnknown, TargetsNamedFromAnUnknownValueOnTheSameLineOfThreeIncludedFilesStayThree) {
    const auto included = "get_filename_component(NAME ${CMAKE_CURRENT_LIST_FILE} NAME_WE)\n"
                          "add_library(${NAME} STATIC x.c)\n";
    const auto result = read({{"CMakeLists.txt", "include(cmake/a.cmake)\ninclude(cmake/b.cmake)\ninclude(cmake/c.cmake)\n"},
                              {"cmake/a.cmake", included},
                              {"cmake/b.cmake", included},
                              {"cmake/c.cmake", included}});

    EXPECT_EQ(result.project.targets().size(), 3U);
    EXPECT_EQ(target(result.project, "${NAME}").definition_file, "cmake/a.cmake");
    EXPECT_EQ(target(result.project, "${NAME} (.:2)").definition_file, "cmake/b.cmake");
    EXPECT_EQ(target(result.project, "${NAME} (.:2) #2").definition_file, "cmake/c.cmake");
}

}  // namespace
}  // namespace agentic_cmake::loader
