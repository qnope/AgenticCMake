#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "tool/condition_edits.h"
#include "tool/option_edits.h"
#include "tool/project_writer.h"
#include "project_writer_test_files.h"

using namespace writer_test;

TEST(ProjectWriterOptions, ChangedDirectoryConditionWrapsItsCallInTheParentFile) {
    const auto start = pending_of(plain_project());
    const auto pending = edited(set_directory_condition(start, "tests", option_condition("ENABLE_LOG")));

    const auto changes = changes_of(plain_project(), pending, PlainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                   "project(demo LANGUAGES CXX)\n"
                                   "option(ENABLE_LOG \"Logging\" OFF)\n"
                                   "\n"
                                   "add_subdirectory(app)\n"
                                   "if(ENABLE_LOG)\n"
                                   "    add_subdirectory(tests)\n"
                                   "endif()\n");
}

TEST(ProjectWriterOptions, NoDirectoryConditionUnwrapsItsCall) {
    const auto start = pending_of(chain_project());
    const auto pending = edited(set_directory_condition(start, "tests", std::nullopt));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, PlainFiles.at("CMakeLists.txt"));
}

TEST(ProjectWriterOptions, NewOptionIsAddedToTheTopLevelFile) {
    const auto start = pending_of(plain_project());
    const auto pending = edited(create_option(start, {.name = "ENABLE_TESTS", .help = "Tests", .default_on = true}));

    const auto changes = changes_of(plain_project(), pending, PlainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                   "project(demo LANGUAGES CXX)\n"
                                   "option(ENABLE_LOG \"Logging\" OFF)\n"
                                   "option(ENABLE_TESTS \"Tests\" ON)\n"
                                   "\n"
                                   "add_subdirectory(app)\n"
                                   "add_subdirectory(tests)\n");
}

TEST(ProjectWriterOptions, ChangedOptionIsRewrittenInTheFileOfItsCall) {
    const auto start = pending_of(chain_project());
    const auto pending = edited(edit_option(start, "ENABLE_X", {.name = "ENABLE_X", .help = "Extra"}));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_TRUE(changes[0].new_text.ends_with("endif()\n"
                                              "target_compile_options(app PRIVATE -Wall)\n"
                                              "option(ENABLE_X \"Extra\" OFF)\n"))
        << changes[0].new_text;
}

TEST(ProjectWriterOptions, DeletedOptionIsRemovedFromTheFileOfItsCall) {
    const auto start = pending_of(chain_project());
    const auto pending = edited(delete_option(start, "ENABLE_X"));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "if(MSVC)\n"
                                   "    target_compile_options(app PRIVATE /W4)\n"
                                   "endif()\n"
                                   "target_compile_options(app PRIVATE -Wall)\n");
}

// B18 / T18 A1: the term of a directory condition removed by deleting its option unwraps its call.
TEST(ProjectWriterOptions, DeletedOptionOfADirectoryConditionUnwrapsItsCall) {
    const auto pending = edited(delete_option(pending_of(chain_project()), "ENABLE_LOG"));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    EXPECT_EQ(new_text(changes, "CMakeLists.txt"), "cmake_minimum_required(VERSION 4.5)\n"
                                                   "project(demo LANGUAGES CXX)\n"
                                                   "\n"
                                                   "add_subdirectory(app)\n"
                                                   "add_subdirectory(tests)\n");
}

TEST(ProjectWriterOptions, TargetAndOptionChangesOfOneFileGiveOneChange) {
    const auto start = pending_of(chain_project());
    auto pending = edited(set_condition(start, "app", SettingCategory::CompileOptions, 0, {}));
    pending = edited(delete_option(pending, "ENABLE_X"));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "target_compile_options(app\n"
                                   "    PRIVATE\n"
                                   "        /W4\n"
                                   "        -Wall\n"
                                   ")\n");
}

TEST(ProjectWriterOptions, AcceptanceChainDirectoryConditionAndNewOption) {
    const auto start = pending_of(plain_project());
    auto pending = edited(set_condition(start, "app", SettingCategory::CompileOptions, 0, in_new_block(msvc())));
    pending = edited(set_condition(pending, "app", SettingCategory::CompileOptions, 1, in_else_of(0)));
    pending = edited(create_option(pending, {.name = "ENABLE_TESTS", .help = "Build the tests"}));
    pending = edited(set_directory_condition(pending, "tests", option_condition("ENABLE_TESTS")));

    const auto changes = changes_of(plain_project(), pending, PlainFiles);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"CMakeLists.txt", "app/CMakeLists.txt"}));
    EXPECT_EQ(changes[0].new_text, "cmake_minimum_required(VERSION 4.5)\n"
                                   "project(demo LANGUAGES CXX)\n"
                                   "option(ENABLE_LOG \"Logging\" OFF)\n"
                                   "option(ENABLE_TESTS \"Build the tests\" OFF)\n"
                                   "\n"
                                   "add_subdirectory(app)\n"
                                   "if(ENABLE_TESTS)\n"
                                   "    add_subdirectory(tests)\n"
                                   "endif()\n");
    EXPECT_EQ(changes[1].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "if(MSVC)\n"
                                   "    target_compile_options(app PRIVATE /W4)\n"
                                   "else()\n"
                                   "    target_compile_options(app PRIVATE -Wall)\n"
                                   "endif()\n");
}
