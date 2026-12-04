#include <expected>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include "loader/file_fetcher.h"
#include "loader/static_reader.h"
#include "static_reader_test_helpers.h"

// The scopes of the static reader: which variables a later condition sees, and which stay undefined.
namespace agentic_cmake::loader {
namespace {

using namespace static_reader_test;

TEST(StaticReader, UnsetVariableIsUndefinedInLaterConditions) {
    const auto result = read({{"CMakeLists.txt",
                               "set(PLAIN 1)\nunset(PLAIN)\n"
                               "if(DEFINED PLAIN)\n add_library(defined)\nendif()\n"
                               "if(PLAIN)\n add_library(yes)\nelse()\n add_library(no)\nendif()\n"}});

    EXPECT_FALSE(has_target(result, "defined"));
    EXPECT_FALSE(has_target(result, "yes"));
    EXPECT_TRUE(has_target(result, "no"));
    EXPECT_FALSE(target(result.project, "no").conditional);
}

TEST(StaticReader, VariableSetInAChildOrLaterIsUndefinedInTheParent) {
    const auto result = read({{"CMakeLists.txt",
                               "if(LATER)\n add_library(early)\nendif()\n"
                               "add_subdirectory(sub)\n"
                               "if(SUBVAR)\n add_library(yes)\nelse()\n add_library(no)\nendif()\n"
                               "set(LATER 1)\n"},
                              {"sub/CMakeLists.txt", "set(SUBVAR 1)\n"}});

    EXPECT_FALSE(has_target(result, "early"));
    EXPECT_FALSE(has_target(result, "yes"));
    EXPECT_TRUE(has_target(result, "no"));
    EXPECT_FALSE(target(result.project, "no").conditional);
}

TEST(StaticReader, ParentScopeSetOfAChildGivesTheParentItsValue) {
    const auto result = read({{"CMakeLists.txt",
                               "set(UP 0)\nunset(UP)\nset(DOWN 0)\nadd_subdirectory(sub)\n"
                               "if(UP)\n add_library(up)\nendif()\n"
                               "if(DOWN)\n add_library(down)\nendif()\n"},
                              {"sub/CMakeLists.txt", "set(UP 1 PARENT_SCOPE)\nset(DOWN 1 PARENT_SCOPE)\n"}});

    EXPECT_TRUE(has_target(result, "up"));
    EXPECT_FALSE(target(result.project, "up").conditional);
    EXPECT_TRUE(has_target(result, "down"));
    EXPECT_FALSE(target(result.project, "down").conditional);
}

TEST(StaticReader, ParentScopeUnsetOfAChildLeavesTheVariableUndefinedInTheParent) {
    const auto result = read({{"CMakeLists.txt",
                               "set(P1 1)\nadd_subdirectory(sub)\n"
                               "if(DEFINED P1)\n add_custom_target(p1_still_defined)\nendif()\n"
                               "if(P1)\n add_custom_target(p1_still_true)\nendif()\n"},
                              {"sub/CMakeLists.txt", "unset(P1 PARENT_SCOPE)\n"}});

    EXPECT_FALSE(has_target(result, "p1_still_defined"));
    EXPECT_FALSE(has_target(result, "p1_still_true"));
}

TEST(StaticReader, ParentScopeChangeInAnUndecidedBranchOfAChildIsUndecidedInTheParent) {
    const auto result = read({{"CMakeLists.txt",
                               "set(GONE 1)\nadd_subdirectory(sub)\n"
                               "if(MAYBE)\n add_custom_target(maybe)\nendif()\n"
                               "if(GONE)\n add_custom_target(gone)\nendif()\n"},
                              {"sub/CMakeLists.txt",
                               "if(WIN32)\n set(MAYBE 1 PARENT_SCOPE)\n unset(GONE PARENT_SCOPE)\nendif()\n"}});

    EXPECT_TRUE(target(result.project, "maybe").conditional);
    EXPECT_TRUE(target(result.project, "gone").conditional);
}

TEST(StaticReader, ParentScopeChangeOfADirectoryDoesNotReachItsOwnScopeThroughAChild) {
    const auto result = read({{"CMakeLists.txt", "add_subdirectory(sub)\n"},
                              {"sub/CMakeLists.txt",
                               "unset(A CACHE)\nset(A 1 PARENT_SCOPE)\nadd_subdirectory(deeper)\n"
                               "if(DEFINED A)\n add_custom_target(a_in_sub)\nendif()\n"},
                              {"sub/deeper/CMakeLists.txt", ""}});

    EXPECT_FALSE(has_target(result, "a_in_sub"));
}

TEST(StaticReader, CacheVariableFirstCreatedInAChildIsSeenByTheParent) {
    const auto result = read({{"CMakeLists.txt",
                               "add_subdirectory(sub)\n"
                               "if(CHILD_OPT)\n add_library(opt)\nendif()\n"
                               "if(NEWC STREQUAL \"x\")\n add_library(newc)\nendif()\n"},
                              {"sub/CMakeLists.txt", "option(CHILD_OPT \"\" ON)\nset(NEWC x CACHE STRING \"\")\n"}});

    EXPECT_TRUE(has_target(result, "opt"));
    EXPECT_FALSE(target(result.project, "opt").conditional);
    EXPECT_TRUE(has_target(result, "newc"));
    EXPECT_FALSE(target(result.project, "newc").conditional);
}

TEST(StaticReader, ForcedCacheSetInAChildGivesTheParentItsValue) {
    const auto result = read({{"CMakeLists.txt",
                               "option(V \"\" ON)\nadd_subdirectory(sub)\n"
                               "if(V)\n add_custom_target(v)\nelse()\n add_custom_target(nv)\nendif()\n"},
                              {"sub/CMakeLists.txt", "set(V OFF CACHE BOOL \"\" FORCE)\n"}});

    EXPECT_FALSE(has_target(result, "v"));
    EXPECT_TRUE(has_target(result, "nv"));
    EXPECT_FALSE(target(result.project, "nv").conditional);
}

TEST(StaticReader, ForcedCacheSetInAGrandchildReachesTheRootUnlessANormalValueHidesIt) {
    const auto result = read({{"CMakeLists.txt",
                               "option(V \"\" ON)\nset(H ON)\nadd_subdirectory(sub)\n"
                               "if(V)\n add_custom_target(v)\nendif()\n"
                               "if(H)\n add_custom_target(h)\nendif()\n"},
                              {"sub/CMakeLists.txt", "add_subdirectory(deeper)\n"},
                              {"sub/deeper/CMakeLists.txt",
                               "set(V OFF CACHE BOOL \"\" FORCE)\nset(H OFF CACHE BOOL \"\" FORCE)\n"}});

    EXPECT_FALSE(has_target(result, "v"));
    EXPECT_TRUE(has_target(result, "h"));
    EXPECT_FALSE(target(result.project, "h").conditional);
}

TEST(StaticReader, CacheSetInAnUndecidedBranchOfAChildIsUndecidedInTheParent) {
    const auto result = read({{"CMakeLists.txt",
                               "option(V \"\" ON)\nadd_subdirectory(sub)\n"
                               "if(V)\n add_custom_target(v)\nendif()\n"
                               "if(NEWC)\n add_custom_target(newc)\nendif()\n"},
                              {"sub/CMakeLists.txt",
                               "if(WIN32)\n set(V OFF CACHE BOOL \"\" FORCE)\n option(NEWC \"\" ON)\nendif()\n"}});

    EXPECT_TRUE(target(result.project, "v").conditional);
    EXPECT_TRUE(target(result.project, "newc").conditional);
}

TEST(StaticReader, EachFileIsReadOnce) {
    int reads = 0;
    const auto files = DemoFiles;
    const FileReader counting = [&](std::string_view path) -> std::expected<std::string, std::string> {
        ++reads;
        return memory_reader(files)(path);
    };

    ASSERT_TRUE(read_project_statically(counting).has_value());
    EXPECT_EQ(reads, 2);
}

TEST(StaticReader, UnsetToTheParentScopeKeepsTheVariableInTheCurrentScope) {
    const auto result = read({{"CMakeLists.txt",
                               "set(X ON)\nunset(X PARENT_SCOPE)\n"
                               "if(X)\n add_library(yes)\nelse()\n add_library(no)\nendif()\n"}});

    EXPECT_TRUE(has_target(result, "yes"));
    EXPECT_FALSE(target(result.project, "yes").conditional);
    EXPECT_FALSE(has_target(result, "no"));
}

TEST(StaticReader, UnsetCacheKeepsTheNormalVariableInLaterConditions) {
    const auto result = read({{"CMakeLists.txt",
                               "set(B ON)\nunset(B CACHE)\n"
                               "if(B)\n add_library(yes)\nelse()\n add_library(no)\nendif()\n"}});

    EXPECT_TRUE(has_target(result, "yes"));
    EXPECT_FALSE(has_target(result, "no"));
}

TEST(StaticReader, UnsetOfTheNormalValueShowsTheCacheValueAgain) {
    const auto result = read({{"CMakeLists.txt",
                               "set(C cached CACHE STRING \"\")\nset(C normal)\nunset(C)\n"
                               "if(C STREQUAL \"cached\")\n add_library(cached)\nendif()\n"}});

    EXPECT_TRUE(has_target(result, "cached"));
    EXPECT_FALSE(target(result.project, "cached").conditional);
}

TEST(StaticReader, UnsetCacheOfACacheOnlyVariableLeavesItUndefined) {
    const auto result = read({{"CMakeLists.txt",
                               "set(D z CACHE STRING \"\")\nunset(D CACHE)\n"
                               "if(DEFINED D)\n add_library(defined)\nelse()\n add_library(undefined)\nendif()\n"}});

    EXPECT_FALSE(has_target(result, "defined"));
    EXPECT_TRUE(has_target(result, "undefined"));
}

TEST(StaticReader, VariableThatAnUndecidedBranchSetsChangesOrUnsetsIsUndecidedAfterIt) {
    const auto result = read({{"CMakeLists.txt",
                               "set(CHANGED a)\nset(GONE ON)\n"
                               "if(WIN32)\n set(NEW ON)\n set(CHANGED b)\n unset(GONE)\nendif()\n"
                               "if(NEW)\n add_library(new)\nendif()\n"
                               "if(CHANGED STREQUAL \"a\")\n add_library(changed)\nendif()\n"
                               "if(GONE)\n add_library(gone)\nendif()\n"
                               "set(NEW OFF)\nif(NEW)\n add_library(reset)\nendif()\n"}});

    EXPECT_TRUE(target(result.project, "new").conditional);
    EXPECT_TRUE(target(result.project, "changed").conditional);
    EXPECT_TRUE(target(result.project, "gone").conditional);
    EXPECT_FALSE(has_target(result, "reset"));
}

TEST(StaticReader, CacheUnsetInAChildLeavesTheCacheOnlyVariableUndefinedInTheParent) {
    const auto result = read({{"CMakeLists.txt",
                               "set(D z CACHE STRING \"\")\nset(E e CACHE STRING \"\")\nset(E n)\n"
                               "add_subdirectory(sub)\n"
                               "if(DEFINED D)\n add_library(d_defined)\nelse()\n add_library(d_undefined)\nendif()\n"
                               "if(DEFINED E)\n add_library(e_defined)\nendif()\n"},
                              {"sub/CMakeLists.txt", "unset(D CACHE)\nunset(E CACHE)\n"}});

    EXPECT_FALSE(has_target(result, "d_defined"));
    EXPECT_TRUE(has_target(result, "d_undefined"));
    EXPECT_FALSE(target(result.project, "d_undefined").conditional);
    EXPECT_TRUE(has_target(result, "e_defined"));
    EXPECT_FALSE(target(result.project, "e_defined").conditional);
}

}  // namespace
}  // namespace agentic_cmake::loader
