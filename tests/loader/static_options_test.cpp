#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "loader/static_options.h"
#include "loader/static_reader.h"
#include "model/project.h"
#include "static_reader_test_helpers.h"

namespace agentic_cmake::loader {
namespace {

using model::DeclaredOption;
using namespace static_reader_test;

TEST(StaticOptions, DeclaredOptionsInReadingOrderWithHelpDefaultFileAndLine) {
    const auto result = read({{"CMakeLists.txt", "project(demo)\noption(B \"B help\" ON)\nadd_subdirectory(lib)\n"
                                                 "option(A \"A help\")\n"},
                              {"lib/CMakeLists.txt", "\noption(C \"C help\" OFF)\n"}});

    const std::vector<DeclaredOption> expected{
        {.name = "B", .help = "B help", .default_on = true, .file = "CMakeLists.txt", .line = 2, .editable = true},
        {.name = "C", .help = "C help", .default_on = false, .file = "lib/CMakeLists.txt", .line = 2,
         .editable = true},
        {.name = "A", .help = "A help", .default_on = false, .file = "CMakeLists.txt", .line = 4, .editable = true}};
    EXPECT_EQ(result.project.options(), expected);
}

TEST(StaticOptions, OptionDeclaredTwiceIsListedOnceAtItsFirstCall) {
    const auto result = read({{"CMakeLists.txt", "option(A \"first\" ON)\noption(A \"second\" OFF)\n"}});

    ASSERT_EQ(result.project.options().size(), 1u);
    EXPECT_EQ(result.project.options()[0].help, "first");
    EXPECT_EQ(result.project.options()[0].line, 1);
}

TEST(StaticOptions, OptionUnderABlockIsNotEditable) {
    const auto result = read({{"CMakeLists.txt", "if(WIN32)\n  option(IN_IF \"\" ON)\nendif()\n"
                                                 "if(TRUE)\n  option(IN_TRUE \"\" ON)\nendif()\n"}});

    ASSERT_EQ(result.project.options().size(), 2u);
    EXPECT_EQ(result.project.options()[0].name, "IN_IF");
    EXPECT_FALSE(result.project.options()[0].editable);
    EXPECT_EQ(result.project.options()[1].name, "IN_TRUE");
    EXPECT_FALSE(result.project.options()[1].editable);
}

TEST(StaticOptions, OptionWrittenWithAVariableIsNotEditable) {
    const auto result = read({{"CMakeLists.txt", "set(P demo)\nset(H help)\n"
                                                 "option(${P}_TESTS \"tests\" ON)\noption(PLAIN \"${H}\" ON)\n"
                                                 "option(VALUE \"v\" ${P})\n"}});

    ASSERT_EQ(result.project.options().size(), 3u);
    EXPECT_EQ(result.project.options()[0].name, "demo_TESTS");
    EXPECT_FALSE(result.project.options()[0].editable);
    EXPECT_EQ(result.project.options()[1].help, "help");
    EXPECT_FALSE(result.project.options()[1].editable);
    EXPECT_TRUE(result.project.options()[2].editable);
}

TEST(StaticOptions, OptionsOfExternalDirectoriesAreLeftOut) {
    const auto result = read({{"CMakeLists.txt", "add_subdirectory(/elsewhere/lib)\noption(MINE \"\" ON)\n"},
                              {"/elsewhere/lib/CMakeLists.txt", "option(THEIRS \"\" ON)\n"}});

    ASSERT_EQ(result.project.options().size(), 1u);
    EXPECT_EQ(result.project.options()[0].name, "MINE");
}

// Real test 3 (run3/projects/ext): `add_subdirectory(../extlib extlib_bin)` reads a directory outside the source
// folder, whose options are not the project's.
TEST(StaticOptions, OptionsOfADirectoryOutsideTheSourceFolderAreLeftOut) {
    const auto result = read({{"CMakeLists.txt", "option(USE_EXT \"\" ON)\nadd_subdirectory(../extlib extlib_bin)\n"},
                              {"../extlib/CMakeLists.txt", "option(EXT_OPT \"an external option\" ON)\n"}});

    ASSERT_EQ(result.project.options().size(), 1u);
    EXPECT_EQ(result.project.options()[0].name, "USE_EXT");
}

const DeclaredOption Tests{.name = "ENABLE_TESTS", .file = "CMakeLists.txt", .line = 1, .editable = true};
const cmake::OptionNames Declared{"ENABLE_TESTS"};

TEST(StaticOptions, BareNameInAnUnrecognizedConditionAndAVariableReferenceAreLockedUses) {
    const std::vector<ListFile> files{
        {.path = "CMakeLists.txt",
         .text = "option(ENABLE_TESTS \"\" OFF)\n"
                 "if(ENABLE_TESTS OR WITH_X)\nelseif(NOT ENABLE_TESTS AND ENABLE_TESTS)\nendif()\n"
                 "while(ENABLE_TESTS)\nendwhile()\n"},
        {.path = "lib/CMakeLists.txt", .text = "message(\"tests: ${ENABLE_TESTS}\")\nset(X ENABLE_TESTS)\n"}};

    const std::vector<OptionUse> expected{{.file = "CMakeLists.txt", .line = 2},
                                          {.file = "CMakeLists.txt", .line = 3},
                                          {.file = "CMakeLists.txt", .line = 5},
                                          {.file = "lib/CMakeLists.txt", .line = 1}};
    EXPECT_EQ(locked_option_uses(files, Tests, Declared), expected);
}

TEST(StaticOptions, TheOptionCallAndRecognizedConditionsAreNoUses) {
    const std::vector<ListFile> files{
        {.path = "CMakeLists.txt",
         .text = "option(ENABLE_TESTS \"\" OFF)\nif(ENABLE_TESTS AND NOT MSVC)\nelseif(NOT ENABLE_TESTS)\nendif()\n"
                 "if(ENABLE_TESTS_OTHER)\nendif()\n"}};

    EXPECT_TRUE(locked_option_uses(files, Tests, Declared).empty());
}

TEST(StaticOptions, AnotherOptionCallOfTheSameNameIsAUse) {
    const std::vector<ListFile> files{
        {.path = "CMakeLists.txt", .text = "option(ENABLE_TESTS \"\" OFF)\n"},
        {.path = "lib/CMakeLists.txt", .text = "option(${ENABLE_TESTS} \"\" OFF)\n"}};

    const std::vector<OptionUse> expected{{.file = "lib/CMakeLists.txt", .line = 1}};
    EXPECT_EQ(locked_option_uses(files, Tests, Declared), expected);
}

// A1: the option, the conditional directory and the locked use of the acceptance project.
TEST(StaticOptions, AcceptanceProjectGivesTheOptionTheDirectoryConditionAndOneLockedUse) {
    const std::string root = "project(demo)\noption(ENABLE_TESTS \"Build the tests\" OFF)\n"
                             "if(ENABLE_TESTS)\n  add_subdirectory(tests)\nendif()\nmessage(${ENABLE_TESTS})\n";
    const auto result = read({{"CMakeLists.txt", root}, {"tests/CMakeLists.txt", "add_executable(unit u.cpp)\n"}});

    ASSERT_EQ(result.project.options().size(), 1u);
    const auto option = result.project.options()[0];
    EXPECT_EQ(option.name, "ENABLE_TESTS");
    EXPECT_TRUE(option.editable);
    const auto& directories = result.project.directories();
    ASSERT_EQ(directories.size(), 2u);
    EXPECT_EQ(directories[1].source_path, "tests");
    const cmake::BlockCondition condition{.option = cmake::OptionTerm{.name = "ENABLE_TESTS"}};
    EXPECT_EQ(directories[1].condition, condition);
    EXPECT_TRUE(directories[1].condition_editable);
    const std::vector<OptionUse> uses{{.file = "CMakeLists.txt", .line = 6}};
    const std::vector<ListFile> files{{.path = "CMakeLists.txt", .text = root}};
    EXPECT_EQ(locked_option_uses(files, option, {"ENABLE_TESTS"}), uses);
}

// B12 / B19: cmake reads `src/CMakeLists.txt` at the add_subdirectory line 7 of the top-level file, before
// its line 13; the files come in the order of their paths, as the Variables panel gives them.
TEST(StaticOptions, LockedUsesAreInTheOrderCMakeReadsThemASubdirectoryAtItsAddSubdirectoryLine) {
    const std::vector<ListFile> files{
        {.path = "CMakeLists.txt",
         .text = "option(ENABLE_TESTS \"\" OFF)\n"
                 "project(demo)\n"
                 "\n\n\n"
                 "add_subdirectory(core)\n"
                 "add_subdirectory(src)\n"
                 "\n\n\n\n\n"
                 "message(${ENABLE_TESTS})\n"},
        {.path = "core/CMakeLists.txt", .text = "add_library(core c.cpp)\n"},
        {.path = "src/CMakeLists.txt",
         .text = "add_subdirectory(inner)\n\n\n\n\n\nmessage(${ENABLE_TESTS})\n"},
        {.path = "src/inner/CMakeLists.txt", .text = "message(${ENABLE_TESTS})\n"},
        {.path = "unreached/CMakeLists.txt", .text = "message(${ENABLE_TESTS})\n"}};

    const std::vector<OptionUse> expected{{.file = "src/inner/CMakeLists.txt", .line = 1},
                                          {.file = "src/CMakeLists.txt", .line = 7},
                                          {.file = "CMakeLists.txt", .line = 13},
                                          {.file = "unreached/CMakeLists.txt", .line = 1}};
    EXPECT_EQ(locked_option_uses(files, Tests, Declared), expected);
}

}  // namespace
}  // namespace agentic_cmake::loader
