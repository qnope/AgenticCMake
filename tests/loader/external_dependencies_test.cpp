#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "loader/external_dependencies.h"
#include "loader/file_api_reply.h"
#include "model/project.h"

using namespace agentic_cmake;
using model::TargetType;

namespace {

// Source folder /fixture/src, build folder /fixture/src/build. Directory 0 is ".", 1 is "/fixture/third",
// 2 is "build/_deps/googletest-src". app links Threads::Threads, Qt6::Widgets (which links Qt6::Core),
// third_lib (which links "dl"), gtest (which links gtest_dep), "m", "/usr/lib/libz.so" and "-pthread";
// its build-order dependencies are third_lib, gtest and, transitively, gtest_dep. tool links "m".
const std::filesystem::path ExternalBuild = std::filesystem::path{AGENTIC_CMAKE_TESTS_DIR} / "loader/data/external_reply";

model::Project read_external_fixture() {
    auto project = loader::read_file_api_reply(ExternalBuild);
    EXPECT_TRUE(project.has_value()) << project.error();
    return project.value_or(model::Project{});
}

model::Target target(const model::Project& project, const std::string& name) {
    const auto found = project.find_target(name);
    EXPECT_TRUE(found.has_value()) << name;
    return found.value_or(model::Target{});
}

bool depends_on(const model::Target& target, const std::string& dependency) {
    return std::ranges::find(target.dependencies, dependency) != target.dependencies.end();
}

}  // namespace

TEST(FileApiReply, ImportedTargetIsExternal) {
    const auto project = read_external_fixture();

    EXPECT_TRUE(target(project, "Threads::Threads").external);
    EXPECT_FALSE(target(project, "app").external);
    EXPECT_FALSE(target(project, "tool").external);
    EXPECT_FALSE(project.directories().at(0).external);
}

TEST(FileApiReply, DirectoryOutsideTheSourceFolderAndItsTargetsAreExternal) {
    const auto project = read_external_fixture();

    EXPECT_EQ(project.directories().at(1).source_path, "/fixture/third");
    EXPECT_TRUE(project.directories().at(1).external);
    EXPECT_TRUE(target(project, "third_lib").external);
}

TEST(FileApiReply, DirectoryInsideTheBuildFolderAndItsTargetsAreExternal) {
    const auto project = read_external_fixture();

    EXPECT_EQ(project.directories().at(2).source_path, "build/_deps/googletest-src");
    EXPECT_TRUE(project.directories().at(2).external);
    EXPECT_TRUE(target(project, "gtest").external);
}

TEST(FileApiReply, LibraryLinkedByNameOrPathIsAnExternalUtilityTarget) {
    const auto project = read_external_fixture();

    for (const auto* name : {"m", "/usr/lib/libz.so"}) {
        const auto library = target(project, name);
        EXPECT_TRUE(library.external) << name;
        EXPECT_EQ(library.type, TargetType::Utility) << name;
        EXPECT_TRUE(depends_on(target(project, "app"), name)) << name;
    }
}

TEST(FileApiReply, LinkFlagGivesNoTarget) {
    const auto project = read_external_fixture();

    EXPECT_FALSE(project.find_target("-pthread").has_value());
    EXPECT_FALSE(depends_on(target(project, "app"), "-pthread"));
}

TEST(FileApiReply, LibraryLinkedByTwoTargetsIsOneTarget) {
    const auto project = read_external_fixture();

    EXPECT_EQ(std::ranges::count(project.targets(), std::string{"m"}, &model::Target::name), 1);
    EXPECT_TRUE(depends_on(target(project, "app"), "m"));
    EXPECT_TRUE(depends_on(target(project, "tool"), "m"));
}

TEST(FileApiReply, OnlyExternalTargetsLinkedByTheProjectAreKeptWithoutDependencies) {
    const auto project = read_external_fixture();

    EXPECT_EQ(target(project, "Qt6::Widgets").dependencies, std::vector<std::string>{});
    EXPECT_EQ(target(project, "third_lib").dependencies, std::vector<std::string>{});
    EXPECT_EQ(target(project, "gtest").dependencies, std::vector<std::string>{});
    for (const auto* name : {"Qt6::Core", "gtest_dep", "dl"}) {
        EXPECT_FALSE(project.find_target(name).has_value()) << name;
    }
    const auto& listed = project.directories().at(0).targets;
    EXPECT_EQ(std::ranges::find(listed, std::string{"Qt6::Core"}), listed.end());
}

TEST(FileApiReply, ExternalTargetOnlyInTheBuildOrderIsNotADependency) {
    const auto project = read_external_fixture();

    EXPECT_FALSE(project.find_target("gtest_dep").has_value());
    EXPECT_FALSE(depends_on(target(project, "app"), "gtest_dep"));
    EXPECT_TRUE(depends_on(target(project, "app"), "gtest"));
    EXPECT_TRUE(depends_on(target(project, "app"), "third_lib"));
}

// In-source build: source and build folders are both /fixture/src, directory 0 is "." with the target app.
TEST(FileApiReply, InSourceBuildKeepsTheProjectTargets) {
    const auto in_source_build = std::filesystem::path{AGENTIC_CMAKE_TESTS_DIR} / "loader/data/in_source_reply";

    const auto project = loader::read_file_api_reply(in_source_build);

    ASSERT_TRUE(project.has_value()) << project.error();
    EXPECT_FALSE(project->directories().at(0).external);
    EXPECT_FALSE(target(*project, "app").external);
}

// find_package() in several directories imports the same target once per directory: the File API lists one
// imported Qt6::Core per directory that linked it, all with the same name.
TEST(ExternalDependencies, ExternalTargetImportedInSeveralDirectoriesIsOneTarget) {
    const std::vector<model::Directory> directories{model::Directory{.source_path = "."},
                                                    model::Directory{.source_path = "src/core"},
                                                    model::Directory{.source_path = "src/gui"}};
    const auto imported = [](std::size_t directory) {
        return model::Target{.name = "Qt6::Core", .directory = directory, .external = true};
    };
    std::vector<model::Target> targets{
        model::Target{.name = "core", .directory = 1, .dependencies = {"Qt6::Core"}},
        imported(1),
        model::Target{.name = "gui", .directory = 2, .dependencies = {"Qt6::Core", "core"}},
        imported(2),
        imported(0)};

    const auto resolved = loader::resolve_external_targets(std::move(targets), directories);

    EXPECT_EQ(std::ranges::count(resolved, std::string{"Qt6::Core"}, &model::Target::name), 1);
    EXPECT_EQ(std::ranges::count(resolved, std::string{"core"}, &model::Target::name), 1);
    EXPECT_EQ(std::ranges::count(resolved, std::string{"gui"}, &model::Target::name), 1);
}
