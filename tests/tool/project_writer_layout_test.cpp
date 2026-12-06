#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <utility>

#include "tool/condition_edits.h"
#include "tool/project_edits.h"
#include "tool/project_writer.h"
#include "project_writer_test_files.h"

// The layout of a rewritten target (FIX2): the comment above a rewritten call moves with it, a removed call or
// chain leaves no two blank lines in a row, and the blank line above a chain stays above it.
using namespace writer_test;

namespace {

constexpr auto TopLevel = "cmake_minimum_required(VERSION 4.5)\n"
                          "project(demo LANGUAGES CXX)\n"
                          "option(ENABLE_SANITIZERS \"Sanitizers\" OFF)\n"
                          "add_subdirectory(app)\n";

Files files_of(std::string app_text) {
    return {{"CMakeLists.txt", TopLevel}, {"app/CMakeLists.txt", std::move(app_text)}};
}

Project project_of(std::vector<Target> targets) {
    std::vector<std::string> names;
    for (const auto& target : targets) {
        names.push_back(target.name);
    }
    return Project{{Directory{.source_path = ".", .subdirectories = {1}, .condition_editable = true},
                    Directory{.source_path = "app", .parent = 0, .targets = names, .condition_editable = true}},
                   std::move(targets),
                   {},
                   {},
                   {},
                   {declared("ENABLE_SANITIZERS", "Sanitizers", false, "CMakeLists.txt", 3)}};
}

SettingValue locked(std::string value, int line) {
    auto result = written(std::move(value), line);
    result.call.lock = CallLock::Written;
    return result;
}

ChainBranch branch(std::size_t chain, std::size_t index) { return {.chain = chain, .branch = index}; }

// src/CMakeLists.txt of the demo project of the real test.
const std::string DemoText = "add_executable(app)\n"
                             "target_sources(app PRIVATE main.cpp)\n"
                             "# warning flags, made conditional by the user\n"
                             "target_compile_options(app PRIVATE /W4 -Wall -O0)\n"
                             "target_link_libraries(app PRIVATE core -fsanitize=address)\n"
                             "target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})\n"
                             "target_compile_definitions(app PRIVATE $<$<BOOL:${ENABLE_SANITIZERS}>:SAN_ON>)\n"
                             "\n"
                             "# written by hand\n"
                             "if(MSVC)\n"
                             "    target_compile_definitions(app PRIVATE ON_MSVC)\n"
                             "elseif(CMAKE_CXX_COMPILER_ID STREQUAL \"GNU\")\n"
                             "    target_compile_definitions(app PRIVATE ON_GCC)\n"
                             "else()\n"
                             "    target_compile_definitions(app PRIVATE ON_OTHER)\n"
                             "endif()\n"
                             "\n"
                             "if(ENABLE_SANITIZERS AND NOT MSVC)\n"
                             "    target_compile_options(app PRIVATE -fsanitize=undefined)\n"
                             "endif()\n"
                             "\n"
                             "target_compile_options(app PRIVATE $<$<CONFIG:Debug>:-g3>)\n";

Target demo_app() {
    auto app = app_target();
    app.declared.sources = {written("main.cpp", 2)};
    app.declared.include_directories = {locked("${CMAKE_CURRENT_SOURCE_DIR}", 6)};
    app.declared.compile_definitions = {locked("$<$<BOOL:${ENABLE_SANITIZERS}>:SAN_ON>", 7),
                                        written("ON_MSVC", 11, branch(0, 0)), written("ON_GCC", 13, branch(0, 1)),
                                        written("ON_OTHER", 15, branch(0, 2))};
    auto debug_g3 = written("-g3", 22);
    debug_g3.configuration = cmake::ConfigurationTerm{.configurations = {cmake::Configuration::Debug}};
    app.declared.compile_options = {written("/W4", 4), written("-Wall", 4), written("-O0", 4),
                                    written("-fsanitize=undefined", 19, branch(1, 0)), debug_g3};
    app.declared.links = {written("core", 5), written("-fsanitize=address", 5)};
    const cmake::BlockCondition gnu{.compiler = cmake::CompilerTerm{.compilers = {cmake::Compiler::Gnu}}};
    const cmake::BlockCondition sanitizers{
        .option = cmake::OptionTerm{.name = "ENABLE_SANITIZERS"},
        .compiler = cmake::CompilerTerm{.compilers = {cmake::Compiler::Msvc}, .negated = true}};
    app.chains = {{msvc(), gnu, std::nullopt}, {sanitizers}};
    app.chain_lines = {{.file = "app/CMakeLists.txt",
                        .first_line = 10,
                        .last_line = 16,
                        .bodies = {{.first_line = 11, .last_line = 11},
                                   {.first_line = 13, .last_line = 13},
                                   {.first_line = 15, .last_line = 15}}},
                       {.file = "app/CMakeLists.txt",
                        .first_line = 18,
                        .last_line = 20,
                        .bodies = {{.first_line = 19, .last_line = 19}}}};
    return app;
}

// run2/projects/t4: `app` with `/W4` in an `if(MSVC)` chain under a comment, between two other blocks.
const std::string T4Text = "cmake_minimum_required(VERSION 3.28)\n"
                           "project(t4 LANGUAGES CXX)\n"
                           "add_library(core INTERFACE)\n"
                           "\n"
                           "add_executable(app main.cpp)\n"
                           "target_link_libraries(app PRIVATE core)\n"
                           "\n"
                           "# a comment about the next line\n"
                           "message(STATUS \"keep me\")\n"
                           "\n"
                           "# MSVC flags\n"
                           "if(MSVC)\n"
                           "    target_compile_options(app PRIVATE /W4)\n"
                           "endif()\n"
                           "\n"
                           "set(X 1)\n";

Target t4_app() {
    auto app = app_target();
    app.definition_line = 5;
    app.declared.sources = {written("main.cpp", 5)};
    app.declared.links = {written("core", 6)};
    app.declared.compile_options = {written("/W4", 13, branch(0, 0))};
    app.chains = {{msvc()}};
    app.chain_lines = {
        {.file = "app/CMakeLists.txt", .first_line = 12, .last_line = 14, .bodies = {{.first_line = 13, .last_line = 13}}}};
    return app;
}

PendingProject with_option(const PendingProject& pending, std::string target, std::string value) {
    return edited(add_value(pending, target, SettingCategory::CompileOptions, std::move(value), Visibility::Private));
}

}  // namespace

TEST(ProjectWriterLayout, CommentAboveACallMovesWithItAndChainsStayAtTheirPlaceWithTheirComment) {
    const auto loaded = project_of({demo_app()});
    const auto pending =
        edited(set_condition(pending_of(loaded), "app", SettingCategory::CompileOptions, 0, in_new_block(msvc())));

    const auto changes = changes_of(loaded, pending, files_of(DemoText));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"),
              "add_executable(app)\n"
              "target_sources(app PRIVATE main.cpp)\n"
              "# warning flags, made conditional by the user\n"
              "target_compile_options(app\n"
              "    PRIVATE\n"
              "        -Wall\n"
              "        -O0\n"
              "        $<$<CONFIG:Debug>:-g3>\n"
              ")\n"
              "target_link_libraries(app\n"
              "    PRIVATE\n"
              "        core\n"
              "        -fsanitize=address\n"
              ")\n"
              "if(MSVC)\n"
              "    target_compile_options(app PRIVATE /W4)\n"
              "endif()\n"
              "target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})\n"
              "target_compile_definitions(app PRIVATE $<$<BOOL:${ENABLE_SANITIZERS}>:SAN_ON>)\n"
              "\n"
              "# written by hand\n"
              "if(MSVC)\n"
              "    target_compile_definitions(app PRIVATE ON_MSVC)\n"
              "elseif(CMAKE_CXX_COMPILER_ID STREQUAL \"GNU\")\n"
              "    target_compile_definitions(app PRIVATE ON_GCC)\n"
              "else()\n"
              "    target_compile_definitions(app PRIVATE ON_OTHER)\n"
              "endif()\n"
              "\n"
              "if(ENABLE_SANITIZERS AND NOT MSVC)\n"
              "    target_compile_options(app PRIVATE -fsanitize=undefined)\n"
              "endif()\n");
}

// Real test 3: a chain is rewritten at its place (run2 t4 moved it above message()), its blank lines kept.
TEST(ProjectWriterLayout, ChainStaysAtItsPlaceWithTheBlankLinesAroundIt) {
    const auto loaded = project_of({t4_app()});
    const auto pending = with_option(pending_of(loaded), "app", "-DNEW");

    const auto changes = changes_of(loaded, pending, files_of(T4Text));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "cmake_minimum_required(VERSION 3.28)\n"
                                                       "project(t4 LANGUAGES CXX)\n"
                                                       "add_library(core INTERFACE)\n"
                                                       "\n"
                                                       "add_executable(app)\n"
                                                       "target_sources(app PRIVATE main.cpp)\n"
                                                       "target_compile_options(app PRIVATE -DNEW)\n"
                                                       "target_link_libraries(app PRIVATE core)\n"
                                                       "\n"
                                                       "# a comment about the next line\n"
                                                       "message(STATUS \"keep me\")\n"
                                                       "\n"
                                                       "# MSVC flags\n"
                                                       "if(MSVC)\n"
                                                       "    target_compile_options(app PRIVATE /W4)\n"
                                                       "endif()\n"
                                                       "\n"
                                                       "set(X 1)\n");
}

// Real test 3 (run3/projects/order): the `if(USE_X)` chain stays after the `option(USE_X ...)` it tests when an
// unconditional value is added, so that a fresh configure still defines HAS_X.
TEST(ProjectWriterLayout, ChainStaysAfterTheOptionItTests) {
    const std::string text = "cmake_minimum_required(VERSION 3.28)\n"
                             "project(order LANGUAGES CXX)\n"
                             "add_executable(app main.cpp)\n"
                             "option(USE_X \"Use X\" ON)\n"
                             "if(USE_X)\n"
                             "    target_compile_definitions(app PRIVATE HAS_X)\n"
                             "endif()\n";
    auto app = app_target();
    app.definition_line = 3;
    app.declared.sources = {written("main.cpp", 3)};
    app.declared.compile_definitions = {written("HAS_X", 6, branch(0, 0))};
    app.chains = {{option_condition("USE_X")}};
    app.chain_lines = {
        {.file = "app/CMakeLists.txt", .first_line = 5, .last_line = 7, .bodies = {{.first_line = 6, .last_line = 6}}}};
    const auto loaded = project_of({app});
    const auto pending = with_option(pending_of(loaded), "app", "-DNEW");

    const auto changes = changes_of(loaded, pending, files_of(text));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "cmake_minimum_required(VERSION 3.28)\n"
                                                       "project(order LANGUAGES CXX)\n"
                                                       "add_executable(app)\n"
                                                       "target_sources(app PRIVATE main.cpp)\n"
                                                       "target_compile_options(app PRIVATE -DNEW)\n"
                                                       "option(USE_X \"Use X\" ON)\n"
                                                       "if(USE_X)\n"
                                                       "    target_compile_definitions(app PRIVATE HAS_X)\n"
                                                       "endif()\n");
}

TEST(ProjectWriterLayout, TargetAfterACollapsedBlankLineIsRewrittenAtItsPlace) {
    const std::string text = "add_executable(app)\n"
                             "\n"
                             "if(MSVC)\n"
                             "    target_compile_options(app PRIVATE /W4)\n"
                             "endif()\n"
                             "\n"
                             "add_library(lib STATIC)\n"
                             "target_compile_options(lib PRIVATE -O1)\n";
    auto app = app_target();
    app.declared.compile_options = {written("/W4", 4, branch(0, 0))};
    app.chains = {{msvc()}};
    app.chain_lines = {
        {.file = "app/CMakeLists.txt", .first_line = 3, .last_line = 5, .bodies = {{.first_line = 4, .last_line = 4}}}};
    auto lib = app_target();
    lib.name = "lib";
    lib.type = TargetType::StaticLibrary;
    lib.definition_line = 7;
    lib.declared.compile_options = {written("-O1", 8)};
    const auto loaded = project_of({app, lib});
    const auto pending = with_option(with_option(pending_of(loaded), "app", "-DNEW"), "lib", "-O2");

    const auto changes = changes_of(loaded, pending, files_of(text));

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "add_executable(app)\n"
                                                       "target_compile_options(app PRIVATE -DNEW)\n"
                                                       "\n"
                                                       "if(MSVC)\n"
                                                       "    target_compile_options(app PRIVATE /W4)\n"
                                                       "endif()\n"
                                                       "\n"
                                                       "add_library(lib STATIC)\n"
                                                       "target_compile_options(lib\n"
                                                       "    PRIVATE\n"
                                                       "        -O1\n"
                                                       "        -O2\n"
                                                       ")\n");
}
