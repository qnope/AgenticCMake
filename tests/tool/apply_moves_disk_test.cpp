#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "apply_command_disk.h"
#include "model/pending_project.h"
#include "model/project.h"
#include "tool/apply_command.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;

namespace {

namespace fs = std::filesystem;

using Files = ApplyCommandDisk::Files;

const Files ProjectFiles{
    {"CMakeLists.txt", "project(demo)\n"
                       "\n"
                       "add_subdirectory(libs)\n"
                       "add_subdirectory(app)\n"},
    {"libs/CMakeLists.txt", "add_subdirectory(core)\n"
                            "add_subdirectory(foo)\n"},
    {"libs/core/CMakeLists.txt", "add_library(core STATIC)\n"
                                 "target_sources(core PRIVATE src/core.cpp)\n"},
    {"libs/core/src/core.cpp", "int core;\n"},
    {"libs/foo/CMakeLists.txt", "add_library(foo STATIC)\n"
                                "target_sources(foo PRIVATE foo.cpp)\n"},
    {"libs/foo/foo.cpp", "int foo;\n"},
    {"app/CMakeLists.txt", "add_executable(app)\n"
                           "target_sources(app PRIVATE main.cpp)\n"},
    {"app/main.cpp", "int main() {}\n"},
};

Target target(std::string name, TargetType type, std::size_t directory, const std::string& file, std::string source) {
    Target result{.name = std::move(name),
                  .type = type,
                  .directory = directory,
                  .definition_file = file,
                  .definition_line = 1,
                  .editable = true};
    result.declared.sources = {
        {.value = std::move(source), .visibility = Visibility::Private, .call = {.file = file, .line = 2}}};
    return result;
}

Target core(std::size_t directory) {
    return target("core", TargetType::StaticLibrary, directory, "libs/core/CMakeLists.txt", "src/core.cpp");
}
Target foo(std::size_t directory) {
    return target("foo", TargetType::StaticLibrary, directory, "libs/foo/CMakeLists.txt", "foo.cpp");
}
Target app(std::size_t directory) {
    return target("app", TargetType::Executable, directory, "app/CMakeLists.txt", "main.cpp");
}

// The project of ProjectFiles.
Project loaded_project() {
    return Project{{Directory{.source_path = ".", .subdirectories = {1, 4}},
                    Directory{.source_path = "libs", .parent = 0, .subdirectories = {2, 3}},
                    Directory{.source_path = "libs/core", .parent = 1, .targets = {"core"}},
                    Directory{.source_path = "libs/foo", .parent = 1, .targets = {"foo"}},
                    Directory{.source_path = "app", .parent = 0, .targets = {"app"}}},
                   {core(2), foo(3), app(4)}};
}

const DiskMove CoreFileMove{.kind = MoveKind::File, .from = "libs/core/src/core.cpp", .to = "app/src/core.cpp"};
const DiskMove FooFolderMove{.kind = MoveKind::Folder, .from = "libs/foo", .to = "app/foo"};

// `core` moved to `app`: `libs/core`, left empty, is no longer in the project.
PendingProject core_moved(const fs::path& folder) {
    return {.source_folder = folder,
            .project = Project{{Directory{.source_path = ".", .subdirectories = {1, 3}},
                                Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
                                Directory{.source_path = "libs/foo", .parent = 1, .targets = {"foo"}},
                                Directory{.source_path = "app", .parent = 0, .targets = {"app", "core"}}},
                               {core(3), foo(2), app(3)}},
            .changed_targets = {"core"},
            .disk_moves = {CoreFileMove}};
}

// The folder `libs/foo` moved to `app/foo`.
PendingProject foo_moved(const fs::path& folder) {
    return {.source_folder = folder,
            .project = Project{{Directory{.source_path = ".", .subdirectories = {1, 4}},
                                Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
                                Directory{.source_path = "libs/core", .parent = 1, .targets = {"core"}},
                                Directory{.source_path = "app/foo", .parent = 4, .targets = {"foo"}},
                                Directory{.source_path = "app", .parent = 0, .subdirectories = {3}, .targets = {"app"}}},
                               {core(2), foo(3), app(4)}},
            .changed_targets = {"foo"},
            .disk_moves = {FooFolderMove}};
}

// The folder `libs/foo` moved to `app/foo` and `core` moved to `app`: `libs/core` is no longer in the project.
PendingProject both_moved(const fs::path& folder) {
    return {.source_folder = folder,
            .project = Project{{Directory{.source_path = ".", .subdirectories = {1, 3}},
                                Directory{.source_path = "libs", .parent = 0},
                                Directory{.source_path = "app/foo", .parent = 3, .targets = {"foo"}},
                                Directory{.source_path = "app", .parent = 0, .subdirectories = {2},
                                          .targets = {"app", "core"}}},
                               {core(3), foo(2), app(3)}},
            .changed_targets = {"core", "foo"},
            .disk_moves = {FooFolderMove, CoreFileMove}};
}

// Every file under `folder` with its text, and every folder with an empty text and a final `/`.
Files disk_of(const fs::path& folder) {
    Files result;
    for (const auto& entry : fs::recursive_directory_iterator{folder}) {
        const auto path = entry.path().lexically_relative(folder).generic_string();
        result[entry.is_directory() ? path + "/" : path] = entry.is_directory() ? "" : text_of(entry.path());
    }
    return result;
}

}  // namespace

TEST_F(ApplyCommandDisk, ApplyOfATargetMoveMovesItsFilesDeletesTheEmptyFolderAndWritesItsCalls) {
    start(ProjectFiles, loaded_project());
    push("Move core", [this](const PendingProject&) { return core_moved(folder); });

    const auto applied = apply_edits(*session, reconfigure());

    ASSERT_TRUE(applied.has_value()) << applied.error();
    EXPECT_EQ(text_of(folder / "app/src/core.cpp"), "int core;\n");
    EXPECT_FALSE(fs::exists(folder / "libs/core"));
    EXPECT_EQ(text_of(folder / "libs/CMakeLists.txt"), "add_subdirectory(foo)\n");
    EXPECT_EQ(text_of(folder / "app/CMakeLists.txt"), "add_executable(app)\n"
                                                      "target_sources(app PRIVATE main.cpp)\n"
                                                      "\n"
                                                      "add_library(core STATIC)\n"
                                                      "target_sources(core PRIVATE src/core.cpp)\n");
    EXPECT_EQ(reconfigures, 1);
}

TEST_F(ApplyCommandDisk, ApplyOfAFolderMoveMovesTheFolderWithAllItsFiles) {
    start(ProjectFiles, loaded_project());
    push("Move libs/foo", [this](const PendingProject&) { return foo_moved(folder); });

    const auto applied = apply_edits(*session, reconfigure());

    ASSERT_TRUE(applied.has_value()) << applied.error();
    EXPECT_FALSE(fs::exists(folder / "libs/foo"));
    EXPECT_EQ(text_of(folder / "app/foo/CMakeLists.txt"), ProjectFiles.at("libs/foo/CMakeLists.txt"));
    EXPECT_EQ(text_of(folder / "app/foo/foo.cpp"), "int foo;\n");
    EXPECT_EQ(text_of(folder / "libs/CMakeLists.txt"), "add_subdirectory(core)\n");
    EXPECT_TRUE(text_of(folder / "app/CMakeLists.txt").ends_with("\nadd_subdirectory(foo)\n"));
}

TEST_F(ApplyCommandDisk, UndoOfAppliedMovesPutsTheDiskBackAsBeforeTheApply) {
    start(ProjectFiles, loaded_project());
    const auto before = disk_of(folder);
    push("Move", [this](const PendingProject&) { return both_moved(folder); });
    ASSERT_TRUE(apply_edits(*session, reconfigure()).has_value());
    ASSERT_NE(disk_of(folder), before);

    stack.undo();

    EXPECT_EQ(disk_of(folder), before);
}

TEST_F(ApplyCommandDisk, RedoOfAppliedMovesPutsTheDiskAsAfterTheApply) {
    start(ProjectFiles, loaded_project());
    push("Move", [this](const PendingProject&) { return both_moved(folder); });
    ASSERT_TRUE(apply_edits(*session, reconfigure()).has_value());
    const auto applied = disk_of(folder);
    ASSERT_FALSE(applied.contains("libs/core/"));
    stack.undo();

    stack.redo();

    EXPECT_EQ(disk_of(folder), applied);
}

TEST_F(ApplyCommandDisk, AFailedRedoKeepsTheMovesForTheNextUndoAndRedo) {
    start(ProjectFiles, loaded_project());
    push("Move", [this](const PendingProject&) { return both_moved(folder); });
    ASSERT_TRUE(apply_edits(*session, reconfigure()).has_value());
    const auto applied = disk_of(folder);
    stack.undo();
    fs::create_directories(folder / "app/foo");
    std::ofstream{folder / "app/foo/blocker"} << "";
    stack.redo();
    ASSERT_FALSE(fs::exists(folder / "app/src/core.cpp"));
    fs::remove_all(folder / "app/foo");

    stack.undo();
    stack.redo();

    EXPECT_EQ(disk_of(folder), applied);
}

TEST_F(ApplyCommandDisk, AFileMoveWhoseSourceNoLongerExistsRefusesTheApplyAndChangesNothing) {
    start(ProjectFiles, loaded_project());
    push("Move", [this](const PendingProject&) { return both_moved(folder); });
    fs::remove(folder / "libs/core/src/core.cpp");
    const auto before = disk_of(folder);

    const auto applied = apply_edits(*session, reconfigure());

    ASSERT_FALSE(applied.has_value());
    EXPECT_TRUE(applied.error().contains("libs/core/src/core.cpp")) << applied.error();
    EXPECT_EQ(disk_of(folder), before);
    EXPECT_EQ(reconfigures, 0);
    EXPECT_TRUE(session->has_pending_edits());
}
