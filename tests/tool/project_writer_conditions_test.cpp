#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

#include "tool/condition_edits.h"
#include "tool/target_structure_edits.h"
#include "tool/project_writer.h"
#include "project_writer_test_files.h"

using namespace writer_test;

TEST(ProjectWriterConditions, ChangedTargetIsWrittenWithItsChainAfterItsUnconditionalCalls) {
    const auto start = pending_of(plain_project());
    auto pending = edited(set_condition(start, "app", SettingCategory::CompileOptions, 0, in_new_block(msvc())));
    pending = edited(set_condition(pending, "app", SettingCategory::CompileOptions, 1, in_else_of(0)));

    const auto changes = changes_of(plain_project(), pending, PlainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "if(MSVC)\n"
                                   "    target_compile_options(app PRIVATE /W4)\n"
                                   "else()\n"
                                   "    target_compile_options(app PRIVATE -Wall)\n"
                                   "endif()\n");
}

TEST(ProjectWriterConditions, ValueWithConfigurationTermIsWrittenAsGeneratorExpression) {
    const auto start = pending_of(plain_project());
    const ConditionRequest debug_only{
        .block = NoBlock{},
        .configuration = cmake::ConfigurationTerm{.configurations = {cmake::Configuration::Debug}}};
    const auto pending = edited(set_condition(start, "app", SettingCategory::CompileOptions, 1, debug_only));

    const auto changes = changes_of(plain_project(), pending, PlainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "target_compile_options(app\n"
                                   "    PRIVATE\n"
                                   "        /W4\n"
                                   "        $<$<CONFIG:Debug>:-Wall>\n"
                                   ")\n");
}

TEST(ProjectWriterConditions, RecognizedChainIsRewrittenInPlaceOfItsLines) {
    const auto start = pending_of(chain_project());
    const auto pending = edited(set_condition(start, "app", SettingCategory::CompileOptions, 1, in_else_of(0)));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "if(MSVC)\n"
                                   "    target_compile_options(app PRIVATE /W4)\n"
                                   "else()\n"
                                   "    target_compile_options(app PRIVATE -Wall)\n"
                                   "endif()\n"
                                   "option(ENABLE_X \"X\" ON)\n");
}

TEST(ProjectWriterConditions, ChainWhoseBranchesWereEmptiedIsRemoved) {
    const auto start = pending_of(chain_project());
    const auto pending = edited(set_condition(start, "app", SettingCategory::CompileOptions, 0, {}));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    ASSERT_EQ(paths(changes), std::vector<std::string>{"app/CMakeLists.txt"});
    EXPECT_EQ(changes[0].new_text, "add_executable(app)\n"
                                   "target_sources(app PRIVATE main.cpp)\n"
                                   "target_compile_options(app\n"
                                   "    PRIVATE\n"
                                   "        /W4\n"
                                   "        -Wall\n"
                                   ")\n"
                                   "option(ENABLE_X \"X\" ON)\n");
}

TEST(ProjectWriterConditions, DeletedTargetRemovesItsChains) {
    const auto start = pending_of(chain_project());
    const auto pending = edited(delete_target(start, "app"));

    const auto changes = changes_of(chain_project(), pending, ChainFiles);

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), "option(ENABLE_X \"X\" ON)\n");
}

TEST(ProjectWriterConditions, NewTargetIsWrittenWithItsChains) {
    const auto start = pending_of(plain_project());
    auto pending = edited(create_target(start, {.name = "cli", .directory = 1}));
    pending = edited(add_value(pending, "cli", SettingCategory::CompileOptions, "/W4", Visibility::Private));
    pending = edited(set_condition(pending, "cli", SettingCategory::CompileOptions, 0, in_new_block(msvc())));

    const auto changes = changes_of(plain_project(), pending, PlainFiles);

    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), PlainFiles.at("app/CMakeLists.txt") +
                                                           "\n"
                                                           "add_executable(cli)\n"
                                                           "target_sources(cli PRIVATE cli.cpp)\n"
                                                           "if(MSVC)\n"
                                                           "    target_compile_options(cli PRIVATE /W4)\n"
                                                           "endif()\n");
}

TEST(ProjectWriterConditions, NoEditOfAProjectWithChainsGivesNoChange) {
    const auto pending = pending_of(chain_project());

    EXPECT_EQ(changes_of(chain_project(), pending, ChainFiles), std::vector<FileChange>{});
}

// A1: `/W4` under MSVC and `-Wall` in the else for app, `tests` under the new option ENABLE_TESTS.
