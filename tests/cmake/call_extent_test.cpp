#include <optional>

#include <gtest/gtest.h>

#include "cmake/call_extent.h"

namespace {

using agentic_cmake::cmake::call_last_line;

}  // namespace

TEST(CallExtent, OneLineCall) {
    EXPECT_EQ(call_last_line("add_library(a STATIC)\n", 1), 1);
}

TEST(CallExtent, MultiLineCall) {
    const auto text = "project(p)\n"
                      "add_executable(app\n"
                      "    main.cpp\n"
                      "    window.cpp\n"
                      ")\n"
                      "add_library(b)\n";
    EXPECT_EQ(call_last_line(text, 2), 5);
    EXPECT_EQ(call_last_line(text, 6), 6);
}

TEST(CallExtent, NestedParenthesesCount) {
    const auto text = "if((A) AND\n"
                      "   (B\n"
                      "   ))\n"
                      "endif()\n";
    EXPECT_EQ(call_last_line(text, 1), 3);
}

TEST(CallExtent, QuotedParenthesesDoNotCount) {
    const auto text = "message(\")\"\n"
                      "  \"a \\\" ) (\"\n"
                      "  b)\n";
    EXPECT_EQ(call_last_line(text, 1), 3);
}

TEST(CallExtent, CommentsDoNotCount) {
    const auto text = "add_executable(app # )\n"
                      "  #[[ )\n"
                      "  ) ]] main.cpp\n"
                      ")\n";
    EXPECT_EQ(call_last_line(text, 1), 4);
}

TEST(CallExtent, BracketArgumentsDoNotCount) {
    const auto text = "set(A [[ ) ]]\n"
                      "  [=[ ]] )\n"
                      "  ]=]\n"
                      "  B)\n";
    EXPECT_EQ(call_last_line(text, 1), 4);
}

TEST(CallExtent, UnclosedCallEndsAtTheLastLine) {
    EXPECT_EQ(call_last_line("project(p)\nadd_library(a\n  a.cpp\n", 2), 3);
    EXPECT_EQ(call_last_line("project(p)\nadd_library(a\n  a.cpp", 2), 3);
}

TEST(CallExtent, LineOutOfRangeGivesNothing) {
    const auto text = "project(p)\nadd_library(a)\n";
    EXPECT_EQ(call_last_line(text, 0), std::nullopt);
    EXPECT_EQ(call_last_line(text, -1), std::nullopt);
    EXPECT_EQ(call_last_line(text, 3), std::nullopt);
}
