#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "model/pending_project.h"
#include "model/project.h"
#include "tool/project_writer.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

using Files = std::map<std::string, std::string, std::less<>>;

const Files MoveFiles{
    {"CMakeLists.txt", "project(demo)\n"
                       "\n"
                       "add_subdirectory(libs)\n"
                       "add_subdirectory(app)\n"},
    {"libs/CMakeLists.txt", "add_subdirectory(core)\n"
                            "add_subdirectory(foo)\n"},
    {"libs/core/CMakeLists.txt", "add_library(core STATIC)\n"
                                 "target_sources(core PRIVATE src/core.cpp)\n"
                                 "add_library(extra STATIC)\n"
                                 "target_sources(extra PRIVATE extra.cpp)\n"},
    {"libs/foo/CMakeLists.txt", "add_library(foo STATIC)\n"
                                "target_sources(foo PRIVATE foo.cpp)\n"},
    {"app/CMakeLists.txt", "add_executable(app)\n"
                           "target_sources(app PRIVATE main.cpp)\n"},
};

// The calls of `core` as they are appended to the file of its new folder.
constexpr std::string_view CoreCalls = "\n"
                                       "add_library(core STATIC)\n"
                                       "target_sources(core PRIVATE src/core.cpp)\n";

// Reads the files of `files`.
ReadFile reader(const Files& files) {
    return [files](const std::string& path) {
        const auto found = files.find(path);
        return found == files.end() ? std::nullopt : std::optional{found->second};
    };
}

// A target of `file` defined on `line`, with its one source on the next line.
Target target(std::string name, TargetType type, std::size_t directory, const std::string& file, int line,
              std::string source) {
    Target result{.name = std::move(name),
                  .type = type,
                  .directory = directory,
                  .definition_file = file,
                  .definition_line = line,
                  .editable = true};
    result.declared.sources = {
        {.value = std::move(source), .visibility = Visibility::Private, .call = {.file = file, .line = line + 1}}};
    return result;
}

Target core() { return target("core", TargetType::StaticLibrary, 2, "libs/core/CMakeLists.txt", 1, "src/core.cpp"); }
Target extra() { return target("extra", TargetType::StaticLibrary, 2, "libs/core/CMakeLists.txt", 3, "extra.cpp"); }
Target foo() { return target("foo", TargetType::StaticLibrary, 3, "libs/foo/CMakeLists.txt", 1, "foo.cpp"); }
Target app() { return target("app", TargetType::Executable, 4, "app/CMakeLists.txt", 1, "main.cpp"); }

// The project of MoveFiles: `core` and `extra` in `libs/core`, `foo` in `libs/foo`, `app` in `app`.
Project loaded_project() {
    return Project{{Directory{.source_path = ".", .subdirectories = {1, 4}},
                    Directory{.source_path = "libs", .parent = 0, .subdirectories = {2, 3}},
                    Directory{.source_path = "libs/core", .parent = 1, .targets = {"core", "extra"}},
                    Directory{.source_path = "libs/foo", .parent = 1, .targets = {"foo"}},
                    Directory{.source_path = "app", .parent = 0, .targets = {"app"}}},
                   {core(), extra(), foo(), app()}};
}

const DiskMove CoreFileMove{.kind = MoveKind::File, .from = "libs/core/src/core.cpp", .to = "app/src/core.cpp"};

// The pending project once `moved` (core in its new folder) is in `app`, its file moved there.
PendingProject core_moved_to_app(Target moved) {
    return {.project = Project{{Directory{.source_path = ".", .subdirectories = {1, 4}},
                                Directory{.source_path = "libs", .parent = 0, .subdirectories = {2, 3}},
                                Directory{.source_path = "libs/core", .parent = 1, .targets = {"extra"}},
                                Directory{.source_path = "libs/foo", .parent = 1, .targets = {"foo"}},
                                Directory{.source_path = "app", .parent = 0, .targets = {"app", "core"}}},
                               {std::move(moved), extra(), foo(), app()}},
            .changed_targets = {"core"},
            .disk_moves = {CoreFileMove}};
}

std::vector<FileChange> changes_of(const PendingProject& pending, const Files& files = MoveFiles) {
    const auto changes = project_changes(loaded_project(), pending, reader(files));
    EXPECT_TRUE(changes.has_value()) << changes.error();
    return changes.value_or(std::vector<FileChange>{});
}

std::vector<std::string> paths(const std::vector<FileChange>& changes) {
    std::vector<std::string> result;
    std::ranges::transform(changes, std::back_inserter(result), &FileChange::path);
    return result;
}

std::string new_text(const std::vector<FileChange>& changes, std::string_view path) {
    const auto found = std::ranges::find(changes, path, &FileChange::path);
    EXPECT_NE(found, changes.end()) << "no change of " << path;
    return found == changes.end() ? std::string{} : found->new_text;
}

void expect_core_moved_to_app(const std::vector<FileChange>& changes) {
    ASSERT_EQ(paths(changes), (std::vector<std::string>{"app/CMakeLists.txt", "libs/core/CMakeLists.txt"}));
    EXPECT_EQ(new_text(changes, "libs/core/CMakeLists.txt"), "add_library(extra STATIC)\n"
                                                             "target_sources(extra PRIVATE extra.cpp)\n");
    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), MoveFiles.at("app/CMakeLists.txt") + std::string{CoreCalls});
}

}  // namespace

TEST(ProjectWriterMoves, MovedTargetLeavesItsOldFileForTheFileOfItsNewFolder) {
    auto moved = core();
    moved.directory = 4;

    expect_core_moved_to_app(changes_of(core_moved_to_app(moved)));
}

TEST(ProjectWriterMoves, MovedTargetWithTheDefinitionFileOfItsNewFolderIsWrittenTheSameWay) {
    auto moved = target("core", TargetType::StaticLibrary, 4, "app/CMakeLists.txt", 0, "src/core.cpp");
    moved.declared.sources.front().call = {};

    expect_core_moved_to_app(changes_of(core_moved_to_app(moved)));
}

// The folder `libs/foo` moved to `app/foo`; as the folder move leaves it, `foo` keeps its definition file.
PendingProject foo_moved_to_app() {
    return {
        .project = Project{{Directory{.source_path = ".", .subdirectories = {1, 4}},
                            Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
                            Directory{.source_path = "libs/core", .parent = 1, .targets = {"core", "extra"}},
                            Directory{.source_path = "app/foo", .parent = 4, .targets = {"foo"}},
                            Directory{.source_path = "app", .parent = 0, .subdirectories = {3}, .targets = {"app"}}},
                           {core(), extra(), foo(), app()}},
        .changed_targets = {"foo"},
        .disk_moves = {{.kind = MoveKind::Folder, .from = "libs/foo", .to = "app/foo"}}};
}

TEST(ProjectWriterMoves, MovedFolderMovesItsAddSubdirectoryToItsNewParent) {
    const auto changes = changes_of(foo_moved_to_app());

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"app/CMakeLists.txt", "libs/CMakeLists.txt"}));
    EXPECT_EQ(new_text(changes, "libs/CMakeLists.txt"), "add_subdirectory(core)\n");
    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), MoveFiles.at("app/CMakeLists.txt") + "\n"
                                                                                           "add_subdirectory(foo)\n");
}

TEST(ProjectWriterMoves, MovedFolderKeepsTheAliasCallsOfItsOldParent) {
    auto files = MoveFiles;
    files["libs/CMakeLists.txt"] = "add_subdirectory(core)\n"
                                   "add_subdirectory(foo)\n"
                                   "add_library(my::foo ALIAS foo)\n";

    const auto changes = changes_of(foo_moved_to_app(), files);

    EXPECT_EQ(new_text(changes, "libs/CMakeLists.txt"), "add_subdirectory(core)\n"
                                                        "add_library(my::foo ALIAS foo)\n");
}

TEST(ProjectWriterMoves, RemovedFolderLeavesItsParentAndItsFileIsNotWritten) {
    // `core` moved to `app` and `extra` deleted leave `libs/core` empty: the pending project no longer has it.
    auto moved = core();
    moved.directory = 3;
    auto kept_foo = foo();
    kept_foo.directory = 2;
    auto kept_app = app();
    kept_app.directory = 3;
    const PendingProject pending{
        .project = Project{{Directory{.source_path = ".", .subdirectories = {1, 3}},
                            Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
                            Directory{.source_path = "libs/foo", .parent = 1, .targets = {"foo"}},
                            Directory{.source_path = "app", .parent = 0, .targets = {"app", "core"}}},
                           {moved, kept_foo, kept_app}},
        .changed_targets = {"core"},
        .disk_moves = {CoreFileMove}};

    const auto changes = changes_of(pending);

    ASSERT_EQ(paths(changes), (std::vector<std::string>{"app/CMakeLists.txt", "libs/CMakeLists.txt"}));
    EXPECT_EQ(new_text(changes, "libs/CMakeLists.txt"), "add_subdirectory(foo)\n");
    EXPECT_EQ(new_text(changes, "app/CMakeLists.txt"), MoveFiles.at("app/CMakeLists.txt") + std::string{CoreCalls});
}
