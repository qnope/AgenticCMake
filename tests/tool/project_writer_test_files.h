#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <optional>
#include <string_view>
#include <string>
#include <utility>
#include <vector>

#include "cmake/block_condition.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/condition_edits.h"
#include "tool/project_writer.h"

// The sample files and projects of the project writer tests with conditions and options.
namespace writer_test {

using namespace agentic_cmake;
using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

// A source folder that does not exist: no file or subdirectory of it exists on disk.
inline const std::filesystem::path NoFolder = "/nonexistent/agentic_cmake_project_writer_test_files";

using Files = std::map<std::string, std::string, std::less<>>;

// `app` in `app/` with `/W4 -Wall` unconditional, `tests` with no condition, `ENABLE_LOG` declared on line 3.
inline const Files PlainFiles{
    {"CMakeLists.txt", "cmake_minimum_required(VERSION 4.5)\n"
                       "project(demo LANGUAGES CXX)\n"
                       "option(ENABLE_LOG \"Logging\" OFF)\n"
                       "\n"
                       "add_subdirectory(app)\n"
                       "add_subdirectory(tests)\n"},
    {"app/CMakeLists.txt", "add_executable(app)\n"
                           "target_sources(app PRIVATE main.cpp)\n"
                           "target_compile_options(app\n"
                                   "    PRIVATE\n"
                                   "        /W4\n"
                                   "        -Wall\n"
                                   ")\n"},
};

// `app` with `/W4` in a recognized `if(MSVC)` chain on lines 3 to 5 and `-Wall` unconditional; `tests` under
// `if(ENABLE_LOG)`; `ENABLE_X` declared in `app/`, after the target.
inline const Files ChainFiles{
    {"CMakeLists.txt", "cmake_minimum_required(VERSION 4.5)\n"
                       "project(demo LANGUAGES CXX)\n"
                       "option(ENABLE_LOG \"Logging\" OFF)\n"
                       "\n"
                       "add_subdirectory(app)\n"
                       "if(ENABLE_LOG)\n"
                       "    add_subdirectory(tests)\n"
                       "endif()\n"},
    {"app/CMakeLists.txt", "add_executable(app)\n"
                           "target_sources(app PRIVATE main.cpp)\n"
                           "if(MSVC)\n"
                           "    target_compile_options(app PRIVATE /W4)\n"
                           "endif()\n"
                           "target_compile_options(app PRIVATE -Wall)\n"
                           "option(ENABLE_X \"X\" ON)\n"},
};

inline cmake::BlockCondition msvc() {
    return {.compiler = cmake::CompilerTerm{.compilers = {cmake::Compiler::Msvc}}};
}

inline cmake::BlockCondition option_condition(std::string name) {
    return {.option = cmake::OptionTerm{.name = std::move(name)}};
}

inline SettingValue written(std::string value, int line, std::optional<ChainBranch> branch = std::nullopt) {
    return {.value = std::move(value),
            .visibility = Visibility::Private,
            .call = {.file = "app/CMakeLists.txt", .line = line},
            .branch = branch};
}

inline DeclaredOption declared(std::string name, std::string help, bool default_on, std::string file, int line) {
    return {.name = std::move(name), .help = std::move(help), .default_on = default_on, .file = std::move(file),
            .line = line, .editable = true};
}

inline std::vector<Directory> directories(std::optional<cmake::BlockCondition> tests_condition) {
    return {Directory{.source_path = ".", .subdirectories = {1, 2}, .condition_editable = true},
            Directory{.source_path = "app", .parent = 0, .targets = {"app"}, .condition_editable = true},
            Directory{.source_path = "tests", .parent = 0, .condition = std::move(tests_condition),
                      .condition_editable = true}};
}

inline Target app_target() {
    return {.name = "app", .type = TargetType::Executable, .directory = 1, .definition_file = "app/CMakeLists.txt",
            .definition_line = 1, .editable = true};
}

// The loaded project of PlainFiles.
inline Project plain_project() {
    auto app = app_target();
    app.declared.sources = {written("main.cpp", 2)};
    app.declared.compile_options = {written("/W4", 3), written("-Wall", 3)};
    return Project{directories(std::nullopt), {app}, {}, {}, {},
                   {declared("ENABLE_LOG", "Logging", false, "CMakeLists.txt", 3)}};
}

// The loaded project of ChainFiles.
inline Project chain_project() {
    auto app = app_target();
    app.declared.sources = {written("main.cpp", 2)};
    app.declared.compile_options = {written("/W4", 4, ChainBranch{.chain = 0, .branch = 0}), written("-Wall", 6)};
    app.chains = {{msvc()}};
    app.chain_lines = {{.file = "app/CMakeLists.txt", .first_line = 3, .last_line = 5}};
    return Project{directories(option_condition("ENABLE_LOG")), {app}, {}, {}, {},
                   {declared("ENABLE_LOG", "Logging", false, "CMakeLists.txt", 3),
                    declared("ENABLE_X", "X", true, "app/CMakeLists.txt", 7)}};
}

inline PendingProject pending_of(Project project) {
    return {.source_folder = NoFolder, .project = std::move(project)};
}

inline PendingProject edited(const EditResult& result) {
    EXPECT_TRUE(result.has_value()) << result.error();
    return result.value_or(PendingProject{});
}

inline std::vector<FileChange> changes_of(const Project& loaded, const PendingProject& pending,
                                         const Files& files) {
    const auto changes = project_changes(loaded, pending, [&](const std::string& path) {
        return files.contains(path) ? std::optional{files.at(path)} : std::nullopt;
    });
    EXPECT_TRUE(changes.has_value()) << changes.error();
    return changes.value_or(std::vector<FileChange>{});
}

inline std::vector<std::string> paths(const std::vector<FileChange>& changes) {
    std::vector<std::string> result;
    std::ranges::transform(changes, std::back_inserter(result), &FileChange::path);
    return result;
}

inline std::string new_text(const std::vector<FileChange>& changes, std::string_view path) {
    const auto found = std::ranges::find(changes, path, &FileChange::path);
    EXPECT_NE(found, changes.end()) << "no change of " << path;
    return found == changes.end() ? std::string{} : found->new_text;
}

inline ConditionRequest in_new_block(cmake::BlockCondition condition) {
    return {.block = NewBlock{.condition = std::move(condition)}};
}

inline ConditionRequest in_else_of(std::size_t chain) { return {.block = ChainBranchRequest{.chain = chain}}; }

}  // namespace writer_test
