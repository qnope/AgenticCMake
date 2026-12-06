#include <gtest/gtest.h>

#include <optional>

#include "cmake/option_edit.h"

namespace {

using agentic_cmake::cmake::add_option;
using agentic_cmake::cmake::OptionCall;
using agentic_cmake::cmake::replace_option;

const OptionCall EnableTests{.name = "ENABLE_TESTS", .help = "Build the tests", .default_on = false};

}  // namespace

TEST(OptionEdit, AddedAfterTheLastUnconditionalOption) {
    const auto text = "project(demo)\n"
                      "option(A \"a\" ON)\n"
                      "option(B\n"
                      "    \"b\" OFF)\n"
                      "if(WIN32)\n"
                      "    option(C \"c\" ON)\n"
                      "endif()\n"
                      "add_subdirectory(src)\n";
    EXPECT_EQ(add_option(text, EnableTests), "project(demo)\n"
                                             "option(A \"a\" ON)\n"
                                             "option(B\n"
                                             "    \"b\" OFF)\n"
                                             "option(ENABLE_TESTS \"Build the tests\" OFF)\n"
                                             "if(WIN32)\n"
                                             "    option(C \"c\" ON)\n"
                                             "endif()\n"
                                             "add_subdirectory(src)\n");
}

TEST(OptionEdit, AddedAfterProjectWhenOnlyAConditionalOptionExists) {
    const auto text = "cmake_minimum_required(VERSION 4.5)\n"
                      "project(demo\n"
                      "    LANGUAGES CXX)\n"
                      "if(WIN32)\n"
                      "    option(C \"c\" ON)\n"
                      "endif()\n";
    EXPECT_EQ(add_option(text, EnableTests), "cmake_minimum_required(VERSION 4.5)\n"
                                             "project(demo\n"
                                             "    LANGUAGES CXX)\n"
                                             "option(ENABLE_TESTS \"Build the tests\" OFF)\n"
                                             "if(WIN32)\n"
                                             "    option(C \"c\" ON)\n"
                                             "endif()\n");
}

TEST(OptionEdit, AddedAfterProjectOnTheLastLineWithoutNewline) {
    EXPECT_EQ(add_option("project(demo)", EnableTests),
              "project(demo)\n"
              "option(ENABLE_TESTS \"Build the tests\" OFF)\n");
}

TEST(OptionEdit, AddedAtTheTopWithoutProject) {
    EXPECT_EQ(add_option("add_subdirectory(src)\n", {.name = "X", .help = "x", .default_on = true}),
              "option(X \"x\" ON)\n"
              "add_subdirectory(src)\n");
}

TEST(OptionEdit, HelpIsQuotedWithEscapes) {
    EXPECT_EQ(add_option("", {.name = "X", .help = R"(say "hi" in C:\dir)", .default_on = true}),
              "option(X \"say \\\"hi\\\" in C:\\\\dir\" ON)\n");
}

TEST(OptionEdit, ReplacingAMultiLineCallWritesItOnOneLine) {
    const auto text = "project(demo)\n"
                      "option(ENABLE_TESTS\n"
                      "    \"Build the tests\"\n"
                      "    OFF)\n"
                      "add_subdirectory(src)\n";
    EXPECT_EQ(replace_option(text, 2, OptionCall{.name = "WITH_TESTS", .help = "Tests", .default_on = true}),
              "project(demo)\n"
              "option(WITH_TESTS \"Tests\" ON)\n"
              "add_subdirectory(src)\n");
}

TEST(OptionEdit, RemovingACallLeavesNoBlankLine) {
    const auto text = "project(demo)\n"
                      "option(A \"a\" ON)\n"
                      "option(B\n"
                      "    \"b\" OFF)\n"
                      "add_subdirectory(src)\n";
    EXPECT_EQ(replace_option(text, 3, std::nullopt), "project(demo)\n"
                                                     "option(A \"a\" ON)\n"
                                                     "add_subdirectory(src)\n");
}

// Real test 3: the options between two blank lines, removed one after the other, leave one blank line.
TEST(OptionEdit, RemovingTheLastCallBetweenTwoBlankLinesLeavesOneBlankLine) {
    const auto text = "project(demo LANGUAGES CXX)\n"
                      "\n"
                      "option(ENABLE_TESTS \"Tests\" ON)\n"
                      "\n"
                      "add_subdirectory(core)\n";
    EXPECT_EQ(replace_option(text, 3, std::nullopt), "project(demo LANGUAGES CXX)\n"
                                                     "\n"
                                                     "add_subdirectory(core)\n");
}

TEST(OptionEdit, AddReplaceThenRemoveGivesBackTheOriginalText) {
    const auto original = "project(demo)\n"
                          "option(A \"a\" ON)\n"
                          "add_subdirectory(src)\n";
    const auto added = add_option(original, EnableTests);
    EXPECT_EQ(added, "project(demo)\n"
                     "option(A \"a\" ON)\n"
                     "option(ENABLE_TESTS \"Build the tests\" OFF)\n"
                     "add_subdirectory(src)\n");
    auto enabled = EnableTests;
    enabled.default_on = true;
    const auto replaced = replace_option(added, 3, enabled);
    EXPECT_EQ(replaced, "project(demo)\n"
                        "option(A \"a\" ON)\n"
                        "option(ENABLE_TESTS \"Build the tests\" ON)\n"
                        "add_subdirectory(src)\n");
    EXPECT_EQ(replace_option(replaced, 3, std::nullopt), original);
}
