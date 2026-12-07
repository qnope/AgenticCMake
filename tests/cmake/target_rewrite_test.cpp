#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "cmake/target_rewrite.h"

namespace {

using agentic_cmake::cmake::append_calls;
using agentic_cmake::cmake::append_subdirectory;
using agentic_cmake::cmake::rewrite_target;
using agentic_cmake::cmake::rewritten_lines;
using agentic_cmake::cmake::TargetCallLines;

}  // namespace

TEST(TargetRewrite, RewritesATargetKeepingTheOtherLines) {
    const auto text = "# The application.\n"
                      "add_executable(app main.cpp)\n"
                      "target_link_libraries(app\n"
                      "    PRIVATE\n"
                      "        core\n"
                      ")\n"
                      "if(WIN32)\n"
                      "    target_sources(app PRIVATE win.cpp)\n"
                      "endif()\n"
                      "add_library(core)\n";
    const auto result = rewrite_target(text, {.add_line = 2, .call_lines = {3}, .chain_ranges = {}},
                                       {"add_executable(app)", "target_sources(app PRIVATE main.cpp)",
                                        "target_link_libraries(app\n    PRIVATE\n        core\n        m\n)"});
    EXPECT_EQ(result, "# The application.\n"
                      "add_executable(app)\n"
                      "target_sources(app PRIVATE main.cpp)\n"
                      "target_link_libraries(app\n"
                      "    PRIVATE\n"
                      "        core\n"
                      "        m\n"
                      ")\n"
                      "if(WIN32)\n"
                      "    target_sources(app PRIVATE win.cpp)\n"
                      "endif()\n"
                      "add_library(core)\n");
}

TEST(TargetRewrite, NewCallsFollowTheAddCallInCategoryOrder) {
    const auto text = "add_library(core)\n";
    const auto result = rewrite_target(text, {.add_line = 1, .call_lines = {}, .chain_ranges = {}},
                                       {"target_link_libraries(core PUBLIC fmt)",
                                        "target_compile_features(core PUBLIC cxx_std_26)",
                                        "target_compile_options(core PRIVATE -Wall)",
                                        "add_library(core STATIC)",
                                        "target_compile_definitions(core PRIVATE A)",
                                        "target_include_directories(core PUBLIC include)",
                                        "target_sources(core PRIVATE core.cpp)"});
    EXPECT_EQ(result, "add_library(core STATIC)\n"
                      "target_sources(core PRIVATE core.cpp)\n"
                      "target_include_directories(core PUBLIC include)\n"
                      "target_compile_definitions(core PRIVATE A)\n"
                      "target_compile_options(core PRIVATE -Wall)\n"
                      "target_compile_features(core PUBLIC cxx_std_26)\n"
                      "target_link_libraries(core PUBLIC fmt)\n");
}

TEST(TargetRewrite, PrecompileHeadersFollowCompileFeaturesBeforeLinks) {
    const auto text = "add_executable(app)\n";
    const auto result = rewrite_target(text, {.add_line = 1, .call_lines = {}, .chain_ranges = {}},
                                       {"target_link_libraries(app PRIVATE core)",
                                        "target_precompile_headers(app REUSE_FROM core)", "add_executable(app)",
                                        "target_compile_features(app PRIVATE cxx_std_26)"});
    EXPECT_EQ(result, "add_executable(app)\n"
                      "target_compile_features(app PRIVATE cxx_std_26)\n"
                      "target_precompile_headers(app REUSE_FROM core)\n"
                      "target_link_libraries(app PRIVATE core)\n");
}

TEST(TargetRewrite, RemovedMultiLineCallsLeaveNoBlankLine) {
    const auto text = "project(p)\n"
                      "add_executable(app\n"
                      "    main.cpp\n"
                      ")\n"
                      "set(X 1)\n"
                      "target_compile_definitions(app\n"
                      "    PRIVATE\n"
                      "        A\n"
                      ")\n"
                      "message(done)\n";
    const auto result = rewrite_target(text, {.add_line = 2, .call_lines = {6}, .chain_ranges = {}},
                                       {"add_executable(app)", "target_sources(app PRIVATE main.cpp)"});
    EXPECT_EQ(result, "project(p)\n"
                      "add_executable(app)\n"
                      "target_sources(app PRIVATE main.cpp)\n"
                      "set(X 1)\n"
                      "message(done)\n");
}

TEST(TargetRewrite, KeepsCommentsBlankLinesOtherTargetsAndLockedCalls) {
    const auto text = "# top\n"
                      "\n"
                      "add_library(other)   # keep  me\n"
                      "add_executable(app)\n"
                      "\n"
                      "  # between\n"
                      "target_sources(app PRIVATE ${SRC})\n"
                      "target_sources(app PRIVATE a.cpp)\n"
                      "\t\n";
    const auto result = rewrite_target(text, {.add_line = 4, .call_lines = {8}, .chain_ranges = {}},
                                       {"add_executable(app)", "target_sources(app PRIVATE b.cpp)"});
    EXPECT_EQ(result, "# top\n"
                      "\n"
                      "add_library(other)   # keep  me\n"
                      "add_executable(app)\n"
                      "target_sources(app PRIVATE b.cpp)\n"
                      "\n"
                      "  # between\n"
                      "target_sources(app PRIVATE ${SRC})\n"
                      "\t\n");
}

TEST(TargetRewrite, NoNewCallRemovesTheTarget) {
    const auto text = "add_library(a)\n"
                      "add_executable(app\n"
                      "    main.cpp)\n"
                      "target_link_libraries(app PRIVATE a)\n"
                      "add_library(b)\n";
    const auto result = rewrite_target(text, {.add_line = 2, .call_lines = {4}, .chain_ranges = {}}, {});
    EXPECT_EQ(result, "add_library(a)\n"
                      "add_library(b)\n");
}

TEST(TargetRewrite, KeepsAMissingFinalNewline) {
    const auto text = "add_executable(app)\nadd_library(b)";
    const auto result = rewrite_target(text, {.add_line = 1, .call_lines = {}, .chain_ranges = {}},
                                       {"add_executable(app)", "target_sources(app PRIVATE main.cpp)"});
    EXPECT_EQ(result, "add_executable(app)\ntarget_sources(app PRIVATE main.cpp)\nadd_library(b)");
}

TEST(TargetRewrite, RemovesAChainAndLeavesNoBlankLine) {
    const auto text = "add_executable(app)\n"
                      "set(X 1)\n"
                      "if(MSVC)\n"
                      "    target_compile_options(app PRIVATE /W4)\n"
                      "endif()\n"
                      "message(done)\n";
    const auto result = rewrite_target(
        text, {.add_line = 1, .call_lines = {}, .chain_ranges = {{.first_line = 3, .last_line = 5}}},
        {"add_executable(app)"});
    EXPECT_EQ(result, "add_executable(app)\n"
                      "set(X 1)\n"
                      "message(done)\n");
}

TEST(TargetRewrite, RemovedCallsAndChainsLeaveNoBlankLineAtTheEnd) {
    const auto text = "add_executable(app)\n"
                      "target_sources(app PRIVATE main.cpp)\n"
                      "\n"
                      "if(MSVC)\n"
                      "    target_compile_options(app PRIVATE /W4)\n"
                      "endif()\n"
                      "\n"
                      "target_compile_options(app PRIVATE -g3)\n";
    const auto result = rewrite_target(
        text, {.add_line = 1, .call_lines = {2, 8}, .chain_ranges = {{.first_line = 4, .last_line = 6}}},
        {"add_executable(app)", "target_sources(app PRIVATE main.cpp)"});
    EXPECT_EQ(result, "add_executable(app)\n"
                      "target_sources(app PRIVATE main.cpp)\n");
}

TEST(TargetRewrite, NewCallsAndBlocksTakeThePlaceOfTheAddCall) {
    const auto text = "project(p)\n"
                      "add_executable(app)\n"
                      "target_link_libraries(app PRIVATE core)\n"
                      "# keep  this comment\n"
                      "if(MSVC)\n"
                      "    target_compile_options(app PRIVATE /W4)\n"
                      "endif()\n"
                      "add_library(core)\n";
    const auto result = rewrite_target(
        text, {.add_line = 2, .call_lines = {3}, .chain_ranges = {{.first_line = 5, .last_line = 7}}},
        {"if(MSVC)\n    target_compile_options(app PRIVATE /W4)\nelse()\n    target_compile_options(app PRIVATE -Wall)\nendif()",
         "if(WIN32)\n    target_sources(app PRIVATE win.cpp)\nendif()",
         "target_link_libraries(app PRIVATE core)", "add_executable(app)"});
    EXPECT_EQ(result, "project(p)\n"
                      "add_executable(app)\n"
                      "target_link_libraries(app PRIVATE core)\n"
                      "if(MSVC)\n"
                      "    target_compile_options(app PRIVATE /W4)\n"
                      "else()\n"
                      "    target_compile_options(app PRIVATE -Wall)\n"
                      "endif()\n"
                      "if(WIN32)\n"
                      "    target_sources(app PRIVATE win.cpp)\n"
                      "endif()\n"
                      "# keep  this comment\n"
                      "add_library(core)\n");
}

TEST(TargetRewrite, RemovesTwoChainsAroundOtherLines) {
    const auto text = "if(WIN32)\n"
                      "    target_sources(app PRIVATE win.cpp)\n"
                      "endif()\n"
                      "set(X 1)\n"
                      "add_executable(app)\n"
                      "  # between\n"
                      "if(MSVC)\n"
                      "    target_compile_options(app PRIVATE /W4)\n"
                      "elseif(APPLE)\n"
                      "    target_compile_options(app PRIVATE -Wall)\n"
                      "endif()\n"
                      "message(done)\n";
    const auto result = rewrite_target(text,
                                       {.add_line = 5,
                                        .call_lines = {},
                                        .chain_ranges = {{.first_line = 1, .last_line = 3},
                                                         {.first_line = 7, .last_line = 11}}},
                                       {"add_executable(app)"});
    EXPECT_EQ(result, "set(X 1)\n"
                      "add_executable(app)\n"
                      "  # between\n"
                      "message(done)\n");
}

TEST(TargetRewrite, DeletedTargetRemovesItsChains) {
    const auto text = "add_library(a)\n"
                      "add_executable(app)\n"
                      "target_link_libraries(app PRIVATE a)\n"
                      "if(MSVC)\n"
                      "    target_compile_options(app PRIVATE /W4)\n"
                      "endif()\n"
                      "add_library(b)\n";
    const auto result = rewrite_target(
        text, {.add_line = 2, .call_lines = {3}, .chain_ranges = {{.first_line = 4, .last_line = 6}}}, {});
    EXPECT_EQ(result, "add_library(a)\n"
                      "add_library(b)\n");
}

TEST(TargetRewrite, RemovedChainBetweenBlankLinesLeavesOneBlankLine) {
    const auto text = "add_executable(app)\n"
                      "message(a)\n"
                      "\n"
                      "if(MSVC)\n"
                      "    target_compile_options(app PRIVATE /W4)\n"
                      "endif()\n"
                      "\n"
                      "message(b)\n";
    const auto result = rewrite_target(
        text, {.add_line = 1, .call_lines = {}, .chain_ranges = {{.first_line = 4, .last_line = 6}}},
        {"add_executable(app)"});
    EXPECT_EQ(result, "add_executable(app)\n"
                      "message(a)\n"
                      "\n"
                      "message(b)\n");
}

TEST(TargetRewrite, DeletedTargetBetweenBlankLinesLeavesOneBlankLine) {
    const auto text = "add_library(a)\n"
                      "\n"
                      "add_executable(app)\n"
                      "\n"
                      "add_library(b)\n";
    const auto result = rewrite_target(text, {.add_line = 3, .call_lines = {}, .chain_ranges = {}}, {});
    EXPECT_EQ(result, "add_library(a)\n"
                      "\n"
                      "add_library(b)\n");
}

TEST(TargetRewrite, CallUnderAPrefixCommentKeepsItsPlaceInTheCallOrder) {
    const auto result = rewrite_target("add_executable(app)\n", {.add_line = 1, .call_lines = {}, .chain_ranges = {}},
                                       {"# links\ntarget_link_libraries(app PRIVATE core)",
                                        "# sources\ntarget_sources(app PRIVATE main.cpp)", "add_executable(app)"});
    EXPECT_EQ(result, "add_executable(app)\n"
                      "# sources\n"
                      "target_sources(app PRIVATE main.cpp)\n"
                      "# links\n"
                      "target_link_libraries(app PRIVATE core)\n");
}

TEST(TargetRewrite, CollapsedBlankLinesAreAmongTheRewrittenLines) {
    const auto text = "add_executable(app)\n"
                      "\n"
                      "if(MSVC)\n"
                      "endif()\n"
                      "\n"
                      "add_library(b)\n";
    const auto lines = rewritten_lines(
        text, {.add_line = 1, .call_lines = {}, .chain_ranges = {{.first_line = 3, .last_line = 4}}}, true);
    EXPECT_EQ(lines, (std::set<int>{1, 3, 4, 5}));
}

TEST(TargetAppend, AppendsOneBlankLineThenTheCalls) {
    const auto result = append_calls(
        "project(p)\n",
        {"add_library(core)", "target_sources(core\n    PRIVATE\n        a.cpp\n        b.cpp\n)"});
    EXPECT_EQ(result, "project(p)\n"
                      "\n"
                      "add_library(core)\n"
                      "target_sources(core\n"
                      "    PRIVATE\n"
                      "        a.cpp\n"
                      "        b.cpp\n"
                      ")\n");
}

TEST(TargetAppend, TextWithoutFinalNewlineGetsOne) {
    EXPECT_EQ(append_calls("project(p)", {"add_library(core)"}), "project(p)\n\nadd_library(core)\n");
}

TEST(TargetAppend, EmptyTextGetsTheCallsOnly) {
    EXPECT_EQ(append_calls("", {"add_library(core)"}), "add_library(core)\n");
}

TEST(TargetAppend, AppendsASubdirectory) {
    EXPECT_EQ(append_subdirectory("project(p)\nadd_subdirectory(y)\n", "x"),
              "project(p)\nadd_subdirectory(y)\n\nadd_subdirectory(x)\n");
}

TEST(TargetAppend, SubdirectoryAlreadyThereChangesNothing) {
    const auto text = "project(p)\nadd_subdirectory(x)\nmessage(end)";
    EXPECT_EQ(append_subdirectory(text, "x"), text);
    const auto spaced = "project(p)\nADD_SUBDIRECTORY( \"x\" )\n";
    EXPECT_EQ(append_subdirectory(spaced, "x"), spaced);
}

TEST(TargetRewriteAlias, NewAliasCallsFollowTheAddCallInTheirOrder) {
    const auto text = "add_library(core)\n"
                      "target_sources(core PRIVATE a.cpp)\n"
                      "add_library(Old::core ALIAS core)\n";
    const auto result = rewrite_target(text, {.add_line = 1, .call_lines = {2}},
                                       {"target_sources(core PRIVATE a.cpp)",
                                        "add_library(Demo::core ALIAS core)",
                                        "add_library(core)",
                                        "add_library(Demo::base ALIAS core)"});
    EXPECT_EQ(result, "add_library(core)\n"
                      "add_library(Demo::core ALIAS core)\n"
                      "add_library(Demo::base ALIAS core)\n"
                      "target_sources(core PRIVATE a.cpp)\n");
}

TEST(TargetRewriteAlias, RemovesAnUnlockedAliasCallWithoutBlankLine) {
    const auto text = "add_executable(app)\n"
                      "message(a)\n"
                      "add_executable(Old::app\n"
                      "    ALIAS app)\n"
                      "message(b)\n";
    const auto result = rewrite_target(text, {.add_line = 1, .call_lines = {}}, {"add_executable(app)"});
    EXPECT_EQ(result, "add_executable(app)\n"
                      "message(a)\n"
                      "message(b)\n");
}

TEST(TargetRewriteAlias, KeepsLockedAliasCalls) {
    const auto text = "add_library(core)\n"
                      "if(WIN32)\n"
                      "  add_library(Win::core ALIAS core)\n"
                      "endif()\n"
                      "function(f)\n"
                      "  add_library(F::core ALIAS core)\n"
                      "endfunction()\n"
                      "add_library(${NS}::core ALIAS core)\n";
    const auto result = rewrite_target(text, {.add_line = 1, .call_lines = {}},
                                       {"add_library(core STATIC)", "add_library(Demo::core ALIAS core)"});
    EXPECT_EQ(result, "add_library(core STATIC)\n"
                      "add_library(Demo::core ALIAS core)\n"
                      "if(WIN32)\n"
                      "  add_library(Win::core ALIAS core)\n"
                      "endif()\n"
                      "function(f)\n"
                      "  add_library(F::core ALIAS core)\n"
                      "endfunction()\n"
                      "add_library(${NS}::core ALIAS core)\n");
}

TEST(TargetRewriteAlias, KeepsCommentsBlankLinesAndAliasesOfOtherTargets) {
    const auto text = "# top\n"
                      "add_library(core)\n"
                      "\n"
                      "# aliases\n"
                      "add_library(Old::core ALIAS core)\n"
                      "add_library(other)\n"
                      "add_library(Old::other ALIAS other)\n"
                      "add_library(Old::core2 ALIAS core2)\n";
    const auto result = rewrite_target(text, {.add_line = 2, .call_lines = {}},
                                       {"add_library(core)", "add_library(New::core ALIAS core)"});
    EXPECT_EQ(result, "# top\n"
                      "add_library(core)\n"
                      "add_library(New::core ALIAS core)\n"
                      "\n"
                      "# aliases\n"
                      "add_library(other)\n"
                      "add_library(Old::other ALIAS other)\n"
                      "add_library(Old::core2 ALIAS core2)\n");
}

TEST(TargetRewriteAlias, DeletedTargetRemovesItsUnlockedAliasCalls) {
    const auto text = "add_library(core)\n"
                      "add_library(Old::core ALIAS core)\n"
                      "if(A)\n"
                      "  add_library(A::core ALIAS core)\n"
                      "endif()\n"
                      "add_library(b)\n";
    const auto result = rewrite_target(text, {.add_line = 1, .call_lines = {}}, {});
    EXPECT_EQ(result, "if(A)\n"
                      "  add_library(A::core ALIAS core)\n"
                      "endif()\n"
                      "add_library(b)\n");
}
