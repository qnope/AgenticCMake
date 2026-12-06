#include <gtest/gtest.h>

#include <algorithm>
#include <expected>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "tool/empty_folder.h"
#include "tool/move_target_edit.h"
#include "tool/project_tools.h"
#include "project_tools_test_helpers.h"

using namespace agentic_cmake::model;
using namespace agentic_cmake::tool;
using namespace agentic_cmake::tool::project_tools_test;

namespace {

Target library(std::string name, std::size_t directory, const std::string& folder, std::string source) {
    const auto file = folder + "/CMakeLists.txt";
    Target result{.name = std::move(name),
                  .type = TargetType::StaticLibrary,
                  .directory = directory,
                  .definition_file = file,
                  .definition_line = 1,
                  .editable = true};
    result.declared.sources = {
        {.value = std::move(source), .visibility = Visibility::Private, .call = {.file = file, .line = 2}}};
    return result;
}

// The folders `.` (external target `ext`), `libs`, `libs/core` (target `core`), `libs/foo` (target `foo`) and
// `app` (target `app`).
Project move_project() {
    std::vector<Directory> directories{
        Directory{.source_path = ".", .subdirectories = {1, 4}, .targets = {"ext"}},
        Directory{.source_path = "libs", .parent = 0, .subdirectories = {2, 3}},
        Directory{.source_path = "libs/core", .parent = 1, .targets = {"core"}},
        Directory{.source_path = "libs/foo", .parent = 1, .targets = {"foo"}},
        Directory{.source_path = "app", .parent = 0, .targets = {"app"}},
    };
    Target ext{.name = "ext", .type = TargetType::StaticLibrary, .directory = 0, .external = true};
    auto app = library("app", 4, "app", "main.cpp");
    app.type = TargetType::Executable;
    return Project{std::move(directories),
                   {ext, library("core", 2, "libs/core", "core.cpp"), library("foo", 3, "libs/foo", "foo.cpp"), app}};
}

using Disk = std::map<std::string, FolderContent>;

Disk move_disk() {
    return Disk{
        {".", {.entries = {"CMakeLists.txt", "libs", "app"},
               .cmake_lists = "add_subdirectory(libs)\nadd_subdirectory(app)\n"}},
        {"libs", {.entries = {"CMakeLists.txt", "core", "foo"},
                  .cmake_lists = "add_subdirectory(core)\nadd_subdirectory(foo)\n"}},
        {"libs/core", {.entries = {"CMakeLists.txt", "core.cpp"},
                       .cmake_lists = "add_library(core STATIC)\ntarget_sources(core PRIVATE core.cpp)\n"}},
        {"libs/foo", {.entries = {"CMakeLists.txt", "foo.cpp"},
                      .cmake_lists = "add_library(foo STATIC)\ntarget_sources(foo PRIVATE foo.cpp)\n"}},
        {"app", {.entries = {"CMakeLists.txt", "main.cpp"},
                 .cmake_lists = "add_executable(app)\ntarget_sources(app PRIVATE main.cpp)\n"}},
    };
}

FolderReader reading(Disk disk) {
    return [disk = std::move(disk)](const std::string& folder) {
        const auto found = disk.find(folder);
        return found == disk.end() ? FolderContent{} : found->second;
    };
}

// The folders on disk of every project, whatever its source folder.
FolderReaderFactory memory_folders() {
    return [](const std::filesystem::path&) { return reading(move_disk()); };
}

std::string folder_of(const PendingProject& pending, std::string_view target) {
    const auto& targets = pending.project.targets();
    const auto& found = *std::ranges::find(targets, target, &Target::name);
    return pending.project.directories()[found.directory].source_path;
}

bool has_folder(const PendingProject& pending, std::string_view folder) {
    return std::ranges::contains(pending.project.directories(), folder, &Directory::source_path);
}

struct ProjectToolsMoveTest : ::testing::Test {
    MemoryPresets files;
    Calls calls;
    ProjectTools tools{calls.callbacks(), files.factory(), memory_folders()};

    void SetUp() override { tools.loaded({.project = move_project(), .source_folder = "/demo"}); }

    [[nodiscard]] PendingProject pending() const { return tools.project().value(); }
};

TEST_F(ProjectToolsMoveTest, MoveTargetPutsTheTargetInTheFolderAsOneStepNamedAfterIt) {
    ASSERT_TRUE(tools.move_target("core", "app").has_value());

    EXPECT_EQ(folder_of(pending(), "core"), "app");
    EXPECT_EQ(tools.state().undo_text, "Move core");
}

TEST_F(ProjectToolsMoveTest, MoveFolderPutsTheFolderUnderTheNewParentAsOneStepNamedAfterIt) {
    ASSERT_TRUE(tools.move_folder("libs/foo", "app").has_value());

    EXPECT_TRUE(has_folder(pending(), "app/foo"));
    EXPECT_FALSE(has_folder(pending(), "libs/foo"));
    EXPECT_EQ(tools.state().undo_text, "Move libs/foo");
}

TEST_F(ProjectToolsMoveTest, UndoOfAMoveGivesBackThePendingProjectBeforeItDiskMovesIncluded) {
    ASSERT_TRUE(tools.move_target("core", "app").has_value());
    const auto before = pending();
    ASSERT_FALSE(before.disk_moves.empty());

    ASSERT_TRUE(tools.move_folder("libs/foo", "app").has_value());
    ASSERT_TRUE(tools.undo().has_value());

    EXPECT_EQ(pending(), before);
    EXPECT_EQ(tools.state().undo_text, "Move core");
}

TEST_F(ProjectToolsMoveTest, CancelAfterTwoMovesDropsEveryPendingMove) {
    const auto loaded = pending();
    ASSERT_TRUE(tools.move_target("core", "app").has_value());
    ASSERT_TRUE(tools.move_folder("libs/foo", "app").has_value());

    ASSERT_TRUE(tools.cancel().has_value());

    EXPECT_TRUE(pending().disk_moves.empty());
    EXPECT_EQ(pending(), loaded);
}

TEST_F(ProjectToolsMoveTest, ARefusedMoveGivesTheMessageOfTheEditAndPushesNothing) {
    const auto state = tools.state();
    const auto project = pending();

    const auto moved = tools.move_target("ext", "app");

    ASSERT_FALSE(moved.has_value());
    EXPECT_EQ(moved.error(), move_target(project, "ext", "app", reading(move_disk())).error());
    EXPECT_EQ(tools.state(), state);
    EXPECT_EQ(pending(), project);
}

TEST_F(ProjectToolsMoveTest, AMoveToTheCurrentFolderPushesNothing) {
    const auto state = tools.state();

    EXPECT_TRUE(tools.move_target("core", "libs/core").has_value());
    EXPECT_TRUE(tools.move_folder("libs/foo", "libs").has_value());

    EXPECT_EQ(tools.state(), state);
}

TEST(ProjectToolsMoveRefusalTest, WithNoProjectLoadedBothMovesAreRefused) {
    MemoryPresets files;
    Calls calls;
    ProjectTools tools{calls.callbacks(), files.factory(), memory_folders()};

    EXPECT_EQ(tools.move_target("core", "app"), (std::unexpected{std::string{"No project is loaded."}}));
    EXPECT_EQ(tools.move_folder("libs/foo", "app"), (std::unexpected{std::string{"No project is loaded."}}));
}

TEST(ProjectToolsMoveRefusalTest, OnAReadOnlyProjectBothMovesAreRefusedAndChangeNothing) {
    MemoryPresets files;
    Calls calls;
    ProjectTools tools{calls.callbacks(), files.factory(), memory_folders()};
    tools.loaded({.project = move_project(), .source_folder = "/demo", .read_only = true});
    const auto state = tools.state();
    const auto project = tools.project().value();

    EXPECT_EQ(tools.move_target("core", "app"), (std::unexpected{std::string{"The project is read-only."}}));
    EXPECT_EQ(tools.move_folder("libs/foo", "app"), (std::unexpected{std::string{"The project is read-only."}}));

    EXPECT_EQ(tools.state(), state);
    EXPECT_EQ(tools.project().value(), project);
}

}  // namespace
