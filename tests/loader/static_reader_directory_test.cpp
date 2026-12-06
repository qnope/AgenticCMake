#include <algorithm>
#include <optional>
#include <string>

#include <gtest/gtest.h>

#include "cmake/block_condition.h"
#include "loader/static_reader.h"
#include "model/project.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using namespace static_reader_test;

// The directory `path` of the project read from `root` and one `CMakeLists.txt` in each of `tests` and `lib`.
model::Directory directory(const std::string& root, const std::string& path) {
    const auto result = read({{"CMakeLists.txt", root},
                              {"tests/CMakeLists.txt", "add_executable(unit u.cpp)\n"},
                              {"lib/CMakeLists.txt", "add_library(lib)\n"}});
    for (const auto& found : result.project.directories()) {
        if (found.source_path == path) {
            return found;
        }
    }
    ADD_FAILURE() << "no directory " << path;
    return {};
}

const std::string Options = "option(ENABLE_TESTS \"\" OFF)\noption(WITH_LIB \"\" ON)\n";

TEST(StaticReaderDirectory, CallAloneInARecognizedBlockGivesItsCondition) {
    const auto tests = directory(Options + "if(ENABLE_TESTS AND NOT MSVC)\n  add_subdirectory(tests)\nendif()\n",
                                 "tests");

    const cmake::BlockCondition expected{.option = cmake::OptionTerm{.name = "ENABLE_TESTS"},
                                         .compiler = cmake::CompilerTerm{.compilers = {cmake::Compiler::Msvc},
                                                                         .negated = true}};
    EXPECT_EQ(tests.condition, expected);
    EXPECT_TRUE(tests.condition_editable);
}

TEST(StaticReaderDirectory, ConditionDecidedTrueOrUndecidedIsRecorded) {
    const auto lib = directory(Options + "if(WITH_LIB)\n  add_subdirectory(lib)\nendif()\n", "lib");
    const auto tests = directory(Options + "if(WIN32)\n  add_subdirectory(tests)\nendif()\n", "tests");

    EXPECT_EQ(lib.condition, (cmake::BlockCondition{.option = cmake::OptionTerm{.name = "WITH_LIB"}}));
    EXPECT_TRUE(lib.condition_editable);
    EXPECT_EQ(tests.condition,
              (cmake::BlockCondition{.platform = cmake::PlatformTerm{.platforms = {cmake::Platform::Windows}}}));
    EXPECT_TRUE(tests.condition_editable);
}

TEST(StaticReaderDirectory, UnconditionalCallIsEditableWithNoCondition) {
    const auto tests = directory(Options + "add_subdirectory(tests)\n", "tests");

    EXPECT_EQ(tests.condition, std::nullopt);
    EXPECT_TRUE(tests.condition_editable);
}

TEST(StaticReaderDirectory, BlockWithAnElseIsNotEditable) {
    const auto tests = directory(Options + "if(WIN32)\n  add_subdirectory(tests)\nelse()\nendif()\n", "tests");

    EXPECT_EQ(tests.condition, std::nullopt);
    EXPECT_FALSE(tests.condition_editable);
}

TEST(StaticReaderDirectory, BlockWithAnElseifIsNotEditable) {
    const auto tests = directory(Options + "if(WIN32)\n  add_subdirectory(tests)\nelseif(APPLE)\nendif()\n", "tests");

    EXPECT_EQ(tests.condition, std::nullopt);
    EXPECT_FALSE(tests.condition_editable);
}

TEST(StaticReaderDirectory, BlockWithAnotherCallIsNotEditable) {
    const auto tests = directory(Options + "if(WIN32)\n  add_subdirectory(tests)\n  message(x)\nendif()\n", "tests");

    EXPECT_EQ(tests.condition, std::nullopt);
    EXPECT_FALSE(tests.condition_editable);
}

TEST(StaticReaderDirectory, UnrecognizedConditionIsNotEditable) {
    const auto tests = directory(Options + "if(UNDECLARED)\n  add_subdirectory(tests)\nendif()\n", "tests");

    EXPECT_EQ(tests.condition, std::nullopt);
    EXPECT_FALSE(tests.condition_editable);
}

TEST(StaticReaderDirectory, NestedBlockIsNotEditable) {
    const auto inner = directory(Options + "if(WIN32)\n  if(WITH_LIB)\n    add_subdirectory(lib)\n  endif()\nendif()\n",
                                 "lib");
    const auto outer = directory(Options + "if(WIN32)\n  if(WITH_LIB)\n    add_subdirectory(lib)\n  endif()\n"
                                           "  add_subdirectory(tests)\nendif()\n",
                                 "tests");

    EXPECT_EQ(inner.condition, std::nullopt);
    EXPECT_FALSE(inner.condition_editable);
    EXPECT_FALSE(outer.condition_editable);
}

// FIX2 (run2/projects/dirs): the `if` branch decided false of a block with an `else`.
TEST(StaticReaderDirectory, CallInABranchDecidedFalseIsListedConditionalAndNotEditable) {
    const auto result = read({{"CMakeLists.txt", Options + "if(ENABLE_TESTS)\n  add_subdirectory(tests)\nelse()\n"
                                                           "  add_subdirectory(lib)\nendif()\n"},
                              {"tests/CMakeLists.txt", "add_executable(unit u.cpp)\n"},
                              {"lib/CMakeLists.txt", "add_library(lib)\n"}});

    const auto& directories = result.project.directories();
    const auto tests = std::ranges::find(directories, std::string{"tests"}, &model::Directory::source_path);
    ASSERT_NE(tests, directories.end());
    EXPECT_EQ(tests->condition, std::nullopt);
    EXPECT_FALSE(tests->condition_editable);
    EXPECT_TRUE(target(result.project, "unit").conditional);
    EXPECT_FALSE(directory(Options + "if(ENABLE_TESTS)\n  add_subdirectory(tests)\nelse()\n"
                                     "  add_subdirectory(lib)\nendif()\n",
                           "lib")
                     .condition_editable);
}

// FIX2 (run2 edge project): the `else` of a block whose `if` is decided true.
TEST(StaticReaderDirectory, CallInABranchAfterABranchDecidedTrueIsListedConditionalAndNotEditable) {
    const auto result = read({{"CMakeLists.txt", Options + "if(WITH_LIB)\n  add_subdirectory(lib)\nelse()\n"
                                                           "  add_subdirectory(tests)\nendif()\n"},
                              {"tests/CMakeLists.txt", "add_executable(unit u.cpp)\n"},
                              {"lib/CMakeLists.txt", "add_library(lib)\n"}});

    const auto& directories = result.project.directories();
    const auto tests = std::ranges::find(directories, std::string{"tests"}, &model::Directory::source_path);
    ASSERT_NE(tests, directories.end());
    EXPECT_FALSE(tests->condition_editable);
    EXPECT_TRUE(target(result.project, "unit").conditional);
    EXPECT_FALSE(target(result.project, "lib").conditional);
}

// FIX2: a nested block in a branch decided false.
TEST(StaticReaderDirectory, CallNestedInABranchDecidedFalseIsListed) {
    const auto inner = directory(Options + "if(ENABLE_TESTS)\n  if(WIN32)\n    add_subdirectory(tests)\n  endif()\n"
                                           "elseif(WITH_LIB)\n  add_subdirectory(lib)\nendif()\n",
                                 "tests");

    EXPECT_EQ(inner.source_path, "tests");
    EXPECT_FALSE(inner.condition_editable);
}

TEST(StaticReaderDirectory, CallInAnIncludedFileIsNotEditable) {
    const auto result = read({{"CMakeLists.txt", "include(cmake/dirs.cmake)\n"},
                              {"cmake/dirs.cmake", "add_subdirectory(lib)\n"},
                              {"lib/CMakeLists.txt", "add_library(lib)\n"}});

    ASSERT_EQ(result.project.directories().size(), 2u);
    EXPECT_FALSE(result.project.directories()[1].condition_editable);
}

// Real test 3 (run3/projects/ext): a directory outside the source folder is never one whose condition the app
// edits, even under a recognized block.
TEST(StaticReaderDirectory, DirectoryOutsideTheSourceFolderHasNoEditableCondition) {
    const auto result = read({{"CMakeLists.txt", "option(USE_EXT \"\" ON)\n"
                                                 "add_subdirectory(../extlib extlib_bin)\n"
                                                 "if(USE_EXT)\n  add_subdirectory(../other other_bin)\nendif()\n"},
                              {"../extlib/CMakeLists.txt", "add_library(extlib INTERFACE)\n"},
                              {"../other/CMakeLists.txt", "add_library(other INTERFACE)\n"}});

    for (const auto& directory : result.project.directories()) {
        if (directory.source_path.starts_with("..")) {
            EXPECT_TRUE(directory.external) << directory.source_path;
            EXPECT_FALSE(directory.condition_editable) << directory.source_path;
        }
    }
}

}  // namespace
}  // namespace agentic_cmake::loader
