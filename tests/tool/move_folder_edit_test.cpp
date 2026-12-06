#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "model/pending_project.h"
#include "model/project.h"
#include "tool/empty_folder.h"
#include "tool/move_folder_edit.h"

using agentic_cmake::model::DeclaringCall;
using agentic_cmake::model::Directory;
using agentic_cmake::model::DiskMove;
using agentic_cmake::model::MoveKind;
using agentic_cmake::model::PendingProject;
using agentic_cmake::model::Project;
using agentic_cmake::model::SettingValue;
using agentic_cmake::model::Target;
using agentic_cmake::model::TargetType;
using agentic_cmake::model::Visibility;
using agentic_cmake::tool::FolderContent;
using agentic_cmake::tool::FolderReader;
using agentic_cmake::tool::move_folder;

namespace {

SettingValue value(std::string text, std::string file) {
    return SettingValue{
        .value = std::move(text), .visibility = Visibility::Private, .call = DeclaringCall{.file = file, .line = 2}};
}

Target target(std::string name, std::size_t directory, std::string folder, std::vector<std::string> sources,
              std::vector<std::string> includes = {}) {
    const auto file = folder == "." ? std::string{"CMakeLists.txt"} : folder + "/CMakeLists.txt";
    Target result{.name = std::move(name), .type = TargetType::StaticLibrary, .directory = directory,
                  .definition_file = file, .editable = true};
    for (auto& source : sources) {
        result.declared.sources.push_back(value(std::move(source), file));
    }
    for (auto& include : includes) {
        result.declared.include_directories.push_back(value(std::move(include), file));
    }
    return result;
}

// The folders `.` (target `top`, which lists `libs/foo/x.cpp`), `libs`, `libs/foo` (target `foo`, include
// `../common/include`), `app` (target `app`), `libs/foo/tests` (target `foo_tests`) and, with `with_common`,
// `libs/common` (target `common`).
PendingProject project(bool with_common = true) {
    std::vector<Directory> directories{
        Directory{.source_path = ".", .subdirectories = {1, 3}, .targets = {"top"}},
        Directory{.source_path = "libs", .parent = 0, .subdirectories = {2}},
        Directory{.source_path = "libs/foo", .parent = 1, .subdirectories = {4}, .targets = {"foo"}},
        Directory{.source_path = "app", .parent = 0, .targets = {"app"}},
        Directory{.source_path = "libs/foo/tests", .parent = 2, .targets = {"foo_tests"}},
    };
    std::vector<Target> targets{
        target("top", 0, ".", {"main.cpp", "libs/foo/x.cpp"}),
        target("foo", 2, "libs/foo", {"foo.cpp", "x.cpp"}, {"../common/include", "include"}),
        target("app", 3, "app", {"main.cpp"}),
        target("foo_tests", 4, "libs/foo/tests", {"foo_test.cpp"}),
    };
    if (with_common) {
        directories[1].subdirectories.push_back(5);
        directories.push_back(Directory{.source_path = "libs/common", .parent = 1, .targets = {"common"}});
        targets.push_back(target("common", 5, "libs/common", {"common.cpp"}));
    }
    return PendingProject{.source_folder = "/src", .project = Project{std::move(directories), std::move(targets)}};
}

using Folders = std::map<std::string, FolderContent>;

Folders disk(std::string libs_cmake_lists = "add_subdirectory(foo)\nadd_subdirectory(common)\n") {
    return Folders{
        {".", FolderContent{.entries = {"CMakeLists.txt", "libs", "app", "main.cpp"},
                            .cmake_lists = "add_subdirectory(libs)\nadd_subdirectory(app)\n"}},
        {"libs", FolderContent{.entries = {"CMakeLists.txt", "foo", "common"},
                               .cmake_lists = std::move(libs_cmake_lists)}},
        {"libs/foo", FolderContent{.entries = {"CMakeLists.txt", "foo.cpp", "x.cpp", "tests", "include"},
                                   .cmake_lists = "add_library(foo)\nadd_subdirectory(tests)\n"}},
        {"app", FolderContent{.entries = {"CMakeLists.txt", "main.cpp"}, .cmake_lists = "add_executable(app)\n"}},
    };
}

FolderReader reading(Folders folders) {
    return [folders = std::move(folders)](const std::string& folder) {
        const auto found = folders.find(folder);
        return found == folders.end() ? FolderContent{} : found->second;
    };
}

PendingProject moved(const PendingProject& pending, const char* folder, const char* new_parent,
                     Folders folders = disk()) {
    auto result = move_folder(pending, folder, new_parent, reading(std::move(folders)));
    EXPECT_TRUE(result.has_value()) << result.error();
    return result.value_or(pending);
}

const Directory* find_folder(const PendingProject& pending, const std::string& path) {
    const auto& directories = pending.project.directories();
    const auto found = std::ranges::find(directories, path, &Directory::source_path);
    return found == directories.end() ? nullptr : &*found;
}

std::string folder_of(const PendingProject& pending, const char* name) {
    return pending.project.directories().at(pending.project.find_target(name)->directory).source_path;
}

std::vector<std::string> values(const std::vector<SettingValue>& settings) {
    std::vector<std::string> texts;
    for (const auto& setting : settings) {
        texts.push_back(setting.value);
    }
    return texts;
}

void expect_refused_naming(const PendingProject& pending, const char* folder, const char* new_parent,
                           const Folders& folders, const std::string& name) {
    const auto result = move_folder(pending, folder, new_parent, reading(folders));
    ASSERT_FALSE(result.has_value());
    EXPECT_TRUE(result.error().contains(name)) << result.error();
}

}  // namespace

TEST(MoveFolderEdit, TheFolderAndItsSubfoldersGoUnderTheNewParentWithTheirTargets) {
    const auto result = moved(project(), "libs/foo", "app");

    ASSERT_NE(find_folder(result, "app/foo"), nullptr);
    ASSERT_NE(find_folder(result, "app/foo/tests"), nullptr);
    EXPECT_EQ(find_folder(result, "libs/foo"), nullptr);
    EXPECT_EQ(find_folder(result, "libs/foo/tests"), nullptr);
    EXPECT_EQ(folder_of(result, "foo"), "app/foo");
    EXPECT_EQ(folder_of(result, "foo_tests"), "app/foo/tests");
    EXPECT_TRUE(result.changed_targets.contains("foo"));
    EXPECT_TRUE(result.changed_targets.contains("foo_tests"));
}

TEST(MoveFolderEdit, TheDiskMovesHoldOneFolderMove) {
    const auto result = moved(project(), "libs/foo", "app");

    EXPECT_EQ(result.disk_moves,
              (std::vector<DiskMove>{DiskMove{.kind = MoveKind::Folder, .from = "libs/foo", .to = "app/foo"}}));
}

TEST(MoveFolderEdit, TheNewParentHasTheFolderAndTheOldParentNoLonger) {
    const auto result = moved(project(), "libs/foo", "app");

    const auto& directories = result.project.directories();
    const auto* moved_folder = find_folder(result, "app/foo");
    ASSERT_NE(moved_folder, nullptr);
    ASSERT_TRUE(moved_folder->parent.has_value());
    EXPECT_EQ(directories.at(*moved_folder->parent).source_path, "app");
    const auto index = static_cast<std::size_t>(moved_folder - directories.data());
    EXPECT_TRUE(std::ranges::contains(find_folder(result, "app")->subdirectories, index));
    for (const auto subdirectory : find_folder(result, "libs")->subdirectories) {
        EXPECT_NE(directories.at(subdirectory).source_path, "app/foo");
    }
    EXPECT_EQ(find_folder(result, "libs")->subdirectories.size(), 1U);
}

TEST(MoveFolderEdit, APathOfTheFolderToOutsideItPointsToTheSameFolderFromTheNewPlace) {
    const auto result = moved(project(), "libs/foo", "app");

    const auto foo = result.project.find_target("foo");
    EXPECT_EQ(values(foo->declared.include_directories),
              (std::vector<std::string>{"../../libs/common/include", "include"}));
    EXPECT_EQ(values(foo->declared.sources), (std::vector<std::string>{"foo.cpp", "x.cpp"}));
}

TEST(MoveFolderEdit, APathFromOutsideIntoTheFolderPointsToTheNewPlace) {
    const auto result = moved(project(), "libs/foo", "app");

    EXPECT_EQ(values(result.project.find_target("top")->declared.sources),
              (std::vector<std::string>{"main.cpp", "app/foo/x.cpp"}));
    EXPECT_TRUE(result.changed_targets.contains("top"));
    EXPECT_FALSE(result.changed_targets.contains("app"));
}

TEST(MoveFolderEdit, TheOldParentLeftEmptyIsRemovedToo) {
    auto folders = disk("# the libraries\nadd_subdirectory(foo)\n");
    folders["libs"].entries = {"CMakeLists.txt", "foo"};

    const auto result = moved(project(false), "libs/foo", "app", folders);

    EXPECT_EQ(find_folder(result, "libs"), nullptr);
    ASSERT_NE(find_folder(result, "app/foo"), nullptr);
    EXPECT_EQ(folder_of(result, "foo"), "app/foo");
    EXPECT_EQ(folder_of(result, "foo_tests"), "app/foo/tests");
}

TEST(MoveFolderEdit, TheOldParentWithAnotherCommandStays) {
    auto folders = disk("set(X 1)\nadd_subdirectory(foo)\n");
    folders["libs"].entries = {"CMakeLists.txt", "foo"};

    const auto result = moved(project(false), "libs/foo", "app", folders);

    EXPECT_NE(find_folder(result, "libs"), nullptr);
}

TEST(MoveFolderEdit, AMoveOntoItselfItsSubfolderOrItsParentChangesNothing) {
    const auto pending = project();

    for (const auto* new_parent : {"libs/foo", "libs/foo/tests", "libs"}) {
        const auto result = move_folder(pending, "libs/foo", new_parent, reading(disk()));
        ASSERT_TRUE(result.has_value()) << new_parent;
        EXPECT_EQ(*result, pending) << new_parent;
    }
}

TEST(MoveFolderEdit, AMoveOntoAFolderThatExistsOnDiskIsRefused) {
    auto folders = disk();
    folders["app"].entries.push_back("foo");

    expect_refused_naming(project(), "libs/foo", "app", folders, "app/foo");
}

TEST(MoveFolderEdit, AMoveOntoAFolderOfTheProjectIsRefused) {
    auto pending = project();
    auto directories = pending.project.directories();
    directories[3].subdirectories.push_back(directories.size());
    directories.push_back(Directory{.source_path = "app/foo", .parent = 3});
    pending.project = Project{std::move(directories), pending.project.targets()};

    expect_refused_naming(pending, "libs/foo", "app", disk(), "app/foo");
}

TEST(MoveFolderEdit, AMoveOntoASourceOfTheProjectIsRefused) {
    auto pending = project();
    auto targets = pending.project.targets();
    targets[2].declared.sources.push_back(value("foo", "app/CMakeLists.txt"));
    pending.project = Project{pending.project.directories(), std::move(targets)};

    expect_refused_naming(pending, "libs/foo", "app", disk(), "app/foo");
}

TEST(MoveFolderEdit, TheTopLevelFolderIsRefused) {
    expect_refused_naming(project(), ".", "app", disk(), ".");
}

TEST(MoveFolderEdit, AnExternalFolderIsRefused) {
    auto pending = project();
    auto directories = pending.project.directories();
    directories[2].external = true;
    pending.project = Project{std::move(directories), pending.project.targets()};

    expect_refused_naming(pending, "libs/foo", "app", disk(), "libs/foo");
}

TEST(MoveFolderEdit, AFolderWhoseAddSubdirectoryIsLockedIsRefused) {
    expect_refused_naming(project(), "libs/foo", "app",
                          disk("if(WITH_FOO)\n  add_subdirectory(foo)\nendif()\nadd_subdirectory(common)\n"),
                          "libs/foo");
}

TEST(MoveFolderEdit, AFolderAddedThroughAVariableIsRefused) {
    expect_refused_naming(project(), "libs/foo", "app",
                          disk("set(DIR foo)\nadd_subdirectory(${DIR})\nadd_subdirectory(common)\n"), "libs/foo");
}

TEST(MoveFolderEdit, ARefusedMoveLeavesThePendingProjectUnchanged) {
    const auto pending = project();
    auto folders = disk();
    folders["app"].entries.push_back("foo");

    const auto result = move_folder(pending, "libs/foo", "app", reading(folders));

    EXPECT_FALSE(result.has_value());
    EXPECT_EQ(pending, project());
}
