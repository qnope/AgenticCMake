#include <gtest/gtest.h>

#include <optional>

#include "cmake/block_condition.h"
#include "cmake/subdirectory_condition.h"

namespace {

using agentic_cmake::cmake::BlockCondition;
using agentic_cmake::cmake::OptionTerm;
using agentic_cmake::cmake::PlatformTerm;
using agentic_cmake::cmake::Platform;
using agentic_cmake::cmake::set_subdirectory_condition;

const BlockCondition EnableTests{.option = OptionTerm{.name = "ENABLE_TESTS"}};

const auto ParentText = "project(demo)\n"
                        "add_subdirectory(src)\n"
                        "add_subdirectory(tests)\n"
                        "install(TARGETS app)\n";

const auto WrappedText = "project(demo)\n"
                         "add_subdirectory(src)\n"
                         "if(ENABLE_TESTS)\n"
                         "    add_subdirectory(tests)\n"
                         "endif()\n"
                         "install(TARGETS app)\n";

}  // namespace

TEST(SubdirectoryCondition, BareCallIsWrappedInABlockAtItsPlace) {
    EXPECT_EQ(set_subdirectory_condition(ParentText, "tests", EnableTests), WrappedText);
}

TEST(SubdirectoryCondition, WrappingKeepsTheIndentOfTheCall) {
    const auto text = "if(TOP)\n"
                      "  add_subdirectory(tests EXCLUDE_FROM_ALL)\n"
                      "  add_subdirectory(src)\n"
                      "endif()\n";
    EXPECT_EQ(set_subdirectory_condition(text, "tests", EnableTests),
              "if(TOP)\n"
              "  if(ENABLE_TESTS)\n"
              "      add_subdirectory(tests EXCLUDE_FROM_ALL)\n"
              "  endif()\n"
              "  add_subdirectory(src)\n"
              "endif()\n");
}

TEST(SubdirectoryCondition, CallAloneInABlockGetsItsBlockReplaced) {
    const auto text = "project(demo)\n"
                      "add_subdirectory(src)\n"
                      "if(WIN32)\n"
                      "  # only on Windows\n"
                      "  add_subdirectory(tests)\n"
                      "endif()\n"
                      "install(TARGETS app)\n";
    const BlockCondition condition{.option = OptionTerm{.name = "ENABLE_TESTS"},
                                   .platform = PlatformTerm{.platforms = {Platform::Linux}, .negated = true}};
    EXPECT_EQ(set_subdirectory_condition(text, "tests", condition), "project(demo)\n"
                                                                     "add_subdirectory(src)\n"
                                                                     "if(ENABLE_TESTS AND NOT LINUX)\n"
                                                                     "    add_subdirectory(tests)\n"
                                                                     "endif()\n"
                                                                     "install(TARGETS app)\n");
}

TEST(SubdirectoryCondition, NoConditionReplacesTheBlockByTheBareCall) {
    EXPECT_EQ(set_subdirectory_condition(WrappedText, "tests", std::nullopt), ParentText);
}

TEST(SubdirectoryCondition, ConditionSetThenRemovedGivesBackTheOriginalText) {
    const auto wrapped = set_subdirectory_condition(ParentText, "tests", EnableTests);
    EXPECT_EQ(set_subdirectory_condition(wrapped, "tests", std::nullopt), ParentText);
}

TEST(SubdirectoryCondition, BlockWithAnotherCallIsNotReplacedButNested) {
    const auto text = "if(WIN32)\n"
                      "    add_subdirectory(tests)\n"
                      "    add_subdirectory(src)\n"
                      "endif()\n";
    EXPECT_EQ(set_subdirectory_condition(text, "tests", EnableTests), "if(WIN32)\n"
                                                                      "    if(ENABLE_TESTS)\n"
                                                                      "        add_subdirectory(tests)\n"
                                                                      "    endif()\n"
                                                                      "    add_subdirectory(src)\n"
                                                                      "endif()\n");
}

TEST(SubdirectoryCondition, BlockWithABranchIsNotReplaced) {
    const auto text = "if(WIN32)\n"
                      "    add_subdirectory(tests)\n"
                      "else()\n"
                      "    add_subdirectory(src)\n"
                      "endif()\n";
    EXPECT_EQ(set_subdirectory_condition(text, "tests", std::nullopt), text);
}

TEST(SubdirectoryCondition, UnknownDirectoryKeepsTheText) {
    EXPECT_EQ(set_subdirectory_condition(ParentText, "docs", EnableTests), ParentText);
}
