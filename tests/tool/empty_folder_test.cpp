#include <cstddef>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "model/pending_project.h"
#include "model/project.h"
#include "tool/empty_folder.h"

using agentic_cmake::model::Directory;
using agentic_cmake::model::PendingProject;
using agentic_cmake::model::Project;
using agentic_cmake::model::Target;
using agentic_cmake::model::TargetType;
using agentic_cmake::tool::FolderContent;
using agentic_cmake::tool::FolderReader;
using agentic_cmake::tool::without_empty_folder;

namespace {

// The folders `.` (target `app`), `libs`, `libs/foo` (with the targets `foo_targets`), and `tools` (target `tool`),
// listed after `libs/foo` so that removing `libs/foo` shifts its index.
PendingProject project_with_foo(std::vector<std::string> foo_targets = {}) {
    std::vector<Directory> directories{
        Directory{.source_path = ".", .subdirectories = {1, 3}, .targets = {"app"}},
        Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
        Directory{.source_path = "libs/foo", .parent = 1, .targets = foo_targets},
        Directory{.source_path = "tools", .parent = 0, .targets = {"tool"}},
    };
    std::vector<Target> targets{
        Target{.name = "app", .type = TargetType::Executable, .directory = 0},
        Target{.name = "tool", .type = TargetType::Executable, .directory = 3},
    };
    for (const auto& name : foo_targets) {
        targets.push_back(Target{.name = name, .type = TargetType::StaticLibrary, .directory = 2});
    }
    return PendingProject{.project = Project{std::move(directories), std::move(targets)}};
}

// A reader that gives every folder the same content.
FolderReader reading(std::vector<std::string> entries, std::string cmake_lists) {
    return [=](const std::string&) { return FolderContent{.entries = entries, .cmake_lists = cmake_lists}; };
}

std::vector<std::string> folder_paths(const PendingProject& pending) {
    std::vector<std::string> paths;
    for (const auto& directory : pending.project.directories()) {
        paths.push_back(directory.source_path);
    }
    return paths;
}

const std::vector<std::string> AllFolders{".", "libs", "libs/foo", "tools"};
const std::vector<std::string> FoldersWithoutFoo{".", "libs", "tools"};

// A folder that holds on disk only a CMakeLists.txt of comments and blank lines.
FolderReader only_comment_cmake_lists() { return reading({"CMakeLists.txt"}, "# comment\n\n"); }

}  // namespace

TEST(EmptyFolder, AFolderWithOnlyACommentCMakeListsIsRemoved) {
    const auto result = without_empty_folder(project_with_foo(), "libs/foo", only_comment_cmake_lists());

    EXPECT_EQ(folder_paths(result), FoldersWithoutFoo);
}

TEST(EmptyFolder, RemovingAFolderKeepsTheOtherFoldersAndTargetsLinked) {
    const auto result = without_empty_folder(project_with_foo(), "libs/foo", only_comment_cmake_lists());

    const auto& directories = result.project.directories();
    ASSERT_EQ(directories.size(), 3U);
    EXPECT_TRUE(directories[1].subdirectories.empty());
    EXPECT_EQ(directories[0].subdirectories, (std::vector<std::size_t>{1, 2}));
    EXPECT_EQ(directories[2].parent, 0U);
    EXPECT_EQ(result.project.find_target("tool")->directory, 2U);
    EXPECT_EQ(result.project.find_target("app")->directory, 0U);
}

TEST(EmptyFolder, AFolderWithAnotherFileOnDiskIsKept) {
    const auto result = without_empty_folder(project_with_foo(), "libs/foo",
                                             reading({"CMakeLists.txt", "README.md"}, "# comment\n\n"));

    EXPECT_EQ(folder_paths(result), AllFolders);
}

TEST(EmptyFolder, AFolderWhoseCMakeListsHasACommandIsKept) {
    const auto result = without_empty_folder(project_with_foo(), "libs/foo", reading({"CMakeLists.txt"}, "set(X 1)"));

    EXPECT_EQ(folder_paths(result), AllFolders);
}

TEST(EmptyFolder, AFolderWithATargetIsKept) {
    const auto result = without_empty_folder(project_with_foo({"foo"}), "libs/foo", only_comment_cmake_lists());

    EXPECT_EQ(folder_paths(result), AllFolders);
    EXPECT_EQ(result.project.find_target("foo")->directory, 2U);
}

TEST(EmptyFolder, AFolderWithAProjectSubfolderIsKept) {
    const auto result = without_empty_folder(project_with_foo(), "libs", reading({"CMakeLists.txt"}, ""));

    EXPECT_EQ(folder_paths(result), AllFolders);
}

TEST(EmptyFolder, AFolderNotOnDiskWithNoTargetIsRemoved) {
    const auto result = without_empty_folder(project_with_foo(), "libs/foo", reading({}, ""));

    EXPECT_EQ(folder_paths(result), FoldersWithoutFoo);
}

TEST(EmptyFolder, TheTopLevelFolderIsKept) {
    const auto pending = PendingProject{.project = Project{{Directory{.source_path = "."}}, {}}};

    const auto result = without_empty_folder(pending, ".", reading({"CMakeLists.txt"}, "# comment\n"));

    EXPECT_EQ(folder_paths(result), (std::vector<std::string>{"."}));
}

TEST(EmptyFolder, TheReaderIsAskedForTheFolderPath) {
    std::vector<std::string> asked;
    const FolderReader reader = [&](const std::string& folder) {
        asked.push_back(folder);
        return FolderContent{.entries = {"CMakeLists.txt"}, .cmake_lists = ""};
    };

    std::ignore = without_empty_folder(project_with_foo(), "libs/foo", reader);

    EXPECT_EQ(asked, (std::vector<std::string>{"libs/foo"}));
}
