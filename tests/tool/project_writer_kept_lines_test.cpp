#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "tool/condition_edits.h"
#include "tool/option_edits.h"
#include "tool/project_edits.h"
#include "tool/project_writer.h"
#include "project_writer_test_files.h"

// The lines of a recognized chain that the writer keeps as written (locked calls, comments), the comment above a
// chain and the blank lines left at the end of a file.
using namespace writer_test;

namespace {

constexpr auto TopLevel = "cmake_minimum_required(VERSION 4.5)\n"
                          "project(demo LANGUAGES CXX)\n"
                          "option(WITH_X \"X\" OFF)\n"
                          "add_subdirectory(app)\n";

SettingValue locked(std::string value, int line, std::optional<ChainBranch> branch) {
    auto result = written(std::move(value), line, branch);
    result.call.lock = CallLock::Written;
    return result;
}

Project project_of(Target app) {
    return Project{directories(std::nullopt), {std::move(app)}, {}, {}, {},
                   {declared("WITH_X", "X", false, "CMakeLists.txt", 3)}};
}

Files files_of(std::string app_text) {
    return {{"CMakeLists.txt", TopLevel}, {"app/CMakeLists.txt", std::move(app_text)}};
}

// The `lossy` project: `/W4` under `if(MSVC)`, a locked `${EXTRA_FLAG}` call in the `else()`.
const std::string LossyText = "add_executable(app)\n"
                              "target_sources(app PRIVATE main.cpp)\n"
                              "if(MSVC)\n"
                              "    target_compile_options(app PRIVATE /W4)\n"
                              "else()\n"
                              "    target_compile_options(app PRIVATE ${EXTRA_FLAG})\n"
                              "endif()\n";

Project lossy_project() {
    auto app = app_target();
    app.declared.sources = {written("main.cpp", 2)};
    app.declared.compile_options = {written("/W4", 4, ChainBranch{.chain = 0, .branch = 0}),
                                    locked("-DEXTRA", 6, ChainBranch{.chain = 0, .branch = 1})};
    app.chains = {{msvc(), std::nullopt}};
    app.chain_lines = {{.file = "app/CMakeLists.txt",
                        .first_line = 3,
                        .last_line = 7,
                        .bodies = {{.first_line = 4, .last_line = 4}, {.first_line = 6, .last_line = 6}}}};
    return project_of(app);
}

PendingProject with_option(const PendingProject& pending, std::string value) {
    return edited(add_value(pending, "app", SettingCategory::CompileOptions, std::move(value), Visibility::Private));
}

}  // namespace

TEST(ProjectWriterKeptLines, LockedCallOfAnElseIsWrittenBackInItsBranch) {
    const auto pending = with_option(pending_of(lossy_project()), "-DNEW");

    const auto changes = changes_of(lossy_project(), pending, files_of(LossyText));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "add_executable(app)\n"
                                                       "target_sources(app PRIVATE main.cpp)\n"
                                                       "target_compile_options(app PRIVATE -DNEW)\n"
                                                       "if(MSVC)\n"
                                                       "    target_compile_options(app PRIVATE /W4)\n"
                                                       "else()\n"
                                                       "    target_compile_options(app PRIVATE ${EXTRA_FLAG})\n"
                                                       "endif()\n");
}

TEST(ProjectWriterKeptLines, LockedCallStaysInTheElseWhenAnElseifIsAddedBeforeIt) {
    auto pending = with_option(pending_of(lossy_project()), "-Wall");
    const cmake::BlockCondition gnu{.compiler = cmake::CompilerTerm{.compilers = {cmake::Compiler::Gnu}}};
    pending = edited(set_condition(pending, "app", SettingCategory::CompileOptions, 2,
                                   {.block = ChainBranchRequest{.chain = 0, .condition = gnu}}));

    const auto changes = changes_of(lossy_project(), pending, files_of(LossyText));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "add_executable(app)\n"
                                                       "target_sources(app PRIVATE main.cpp)\n"
                                                       "if(MSVC)\n"
                                                       "    target_compile_options(app PRIVATE /W4)\n"
                                                       "elseif(CMAKE_CXX_COMPILER_ID STREQUAL \"GNU\")\n"
                                                       "    target_compile_options(app PRIVATE -Wall)\n"
                                                       "else()\n"
                                                       "    target_compile_options(app PRIVATE ${EXTRA_FLAG})\n"
                                                       "endif()\n");
}

TEST(ProjectWriterKeptLines, CommentAndLockedCallOfABranchAreKeptWhenValuesJoinIt) {
    const std::string text = "add_executable(app)\n"
                             "target_sources(app PRIVATE main.cpp)\n"
                             "if(MSVC)\n"
                             "    # a comment in a branch\n"
                             "    target_compile_options(app PRIVATE ${SOME_VAR} /plain)\n"
                             "endif()\n";
    auto app = app_target();
    app.declared.sources = {written("main.cpp", 2)};
    app.declared.compile_options = {locked("${SOME_VAR}", 5, ChainBranch{}), locked("/plain", 5, ChainBranch{})};
    app.chains = {{msvc()}};
    app.chain_lines = {
        {.file = "app/CMakeLists.txt", .first_line = 3, .last_line = 6, .bodies = {{.first_line = 4, .last_line = 5}}}};
    auto pending = with_option(pending_of(project_of(app)), "/W4");
    pending = edited(set_condition(pending, "app", SettingCategory::CompileOptions, 2, in_new_block(msvc())));

    const auto changes = changes_of(project_of(app), pending, files_of(text));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "add_executable(app)\n"
                                                       "target_sources(app PRIVATE main.cpp)\n"
                                                       "if(MSVC)\n"
                                                       "    # a comment in a branch\n"
                                                       "    target_compile_options(app PRIVATE ${SOME_VAR} /plain)\n"
                                                       "    target_compile_options(app PRIVATE /W4)\n"
                                                       "endif()\n");
}

TEST(ProjectWriterKeptLines, KeptLinesOfAnIfLeftWithNoTermBecomeUnconditional) {
    const std::string text = "add_executable(app)\n"
                             "target_sources(app PRIVATE main.cpp)\n"
                             "if(WITH_X)\n"
                             "    # x support\n"
                             "    target_link_libraries(app PRIVATE ${X_LIB})\n"
                             "    target_compile_definitions(app PRIVATE HAS_X)\n"
                             "else()\n"
                             "    target_compile_definitions(app PRIVATE NO_X)\n"
                             "endif()\n";
    auto app = app_target();
    app.declared.sources = {written("main.cpp", 2)};
    app.declared.links = {locked("x", 5, ChainBranch{})};
    app.declared.compile_definitions = {written("HAS_X", 6, ChainBranch{}),
                                        written("NO_X", 8, ChainBranch{.chain = 0, .branch = 1})};
    app.chains = {{option_condition("WITH_X"), std::nullopt}};
    app.chain_lines = {{.file = "app/CMakeLists.txt",
                        .first_line = 3,
                        .last_line = 9,
                        .bodies = {{.first_line = 4, .last_line = 6}, {.first_line = 8, .last_line = 8}}}};
    const auto pending = edited(delete_option(pending_of(project_of(app)), "WITH_X"));

    const auto changes = changes_of(project_of(app), pending, files_of(text));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "add_executable(app)\n"
                                                       "target_sources(app PRIVATE main.cpp)\n"
                                                       "target_compile_definitions(app PRIVATE HAS_X)\n"
                                                       "# x support\n"
                                                       "target_link_libraries(app PRIVATE ${X_LIB})\n");
}

TEST(ProjectWriterKeptLines, ChainStaysAtItsPlaceWithItsCommentAndNoBlankLineIsLeftAtTheEnd) {
    const std::string text = "add_executable(app)\n"
                             "target_sources(app PRIVATE main.cpp)\n"
                             "target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})\n"
                             "\n"
                             "# written by hand\n"
                             "if(MSVC)\n"
                             "    target_compile_definitions(app PRIVATE ON_MSVC)\n"
                             "endif()\n"
                             "\n"
                             "target_compile_options(app PRIVATE -g3)\n";
    auto app = app_target();
    app.declared.sources = {written("main.cpp", 2)};
    app.declared.include_directories = {locked("src", 3, std::nullopt)};
    app.declared.compile_definitions = {written("ON_MSVC", 7, ChainBranch{})};
    app.declared.compile_options = {written("-g3", 10)};
    app.chains = {{msvc()}};
    app.chain_lines = {
        {.file = "app/CMakeLists.txt", .first_line = 6, .last_line = 8, .bodies = {{.first_line = 7, .last_line = 7}}}};
    const auto pending = with_option(pending_of(project_of(app)), "-O0");

    const auto changes = changes_of(project_of(app), pending, files_of(text));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"),
              "add_executable(app)\n"
              "target_sources(app PRIVATE main.cpp)\n"
              "target_compile_options(app\n"
              "    PRIVATE\n"
              "        -g3\n"
              "        -O0\n"
              ")\n"
              "target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})\n"
              "\n"
              "# written by hand\n"
              "if(MSVC)\n"
              "    target_compile_definitions(app PRIVATE ON_MSVC)\n"
              "endif()\n");
}
