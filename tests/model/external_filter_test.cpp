#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "model/external_filter.h"
#include "model/project.h"

using namespace agentic_cmake::model;

namespace {

// app -> {lib, zlib}, where zlib is an external target of an external directory.
Project make_project_with_external() {
    return Project{
        {
            Directory{.source_path = ".", .parent = std::nullopt, .subdirectories = {1, 2}, .targets = {"app"}},
            Directory{.source_path = "lib", .parent = 0, .subdirectories = {}, .targets = {"lib"}},
            Directory{.source_path = "build/_deps/zlib-src", .parent = 0, .subdirectories = {},
                      .targets = {"zlib"}, .external = true},
        },
        {
            Target{.name = "app", .type = TargetType::Executable, .directory = 0, .dependencies = {"lib", "zlib"}},
            Target{.name = "lib", .type = TargetType::StaticLibrary, .directory = 1, .dependencies = {}},
            Target{.name = "zlib", .type = TargetType::StaticLibrary, .directory = 2, .dependencies = {},
                   .external = true},
        }};
}

std::vector<std::string> target_names(const Project& project) {
    std::vector<std::string> names;
    for (const auto& target : project.targets()) {
        names.push_back(target.name);
    }
    return names;
}

}  // namespace

TEST(ExternalFilter, RemovesTheExternalTargetsAndTheDependenciesOnThem) {
    const auto result = without_external_targets(make_project_with_external());

    EXPECT_EQ(target_names(result), (std::vector<std::string>{"app", "lib"}));
    EXPECT_EQ(result.find_target("app")->dependencies, std::vector<std::string>{"lib"});
    EXPECT_EQ(result.find_target("lib")->dependencies, std::vector<std::string>{});
}

TEST(ExternalFilter, KeepsAProjectWithoutExternalTargetUnchanged) {
    const Project project{
        {Directory{.source_path = ".", .parent = std::nullopt, .subdirectories = {}, .targets = {"app", "core"}}},
        {
            Target{.name = "app", .type = TargetType::Executable, .directory = 0, .dependencies = {"core"},
                   .definition_file = "CMakeLists.txt", .definition_line = 3},
            Target{.name = "core", .type = TargetType::StaticLibrary, .directory = 0, .dependencies = {},
                   .definition_file = "CMakeLists.txt", .definition_line = 1},
        }};

    const auto result = without_external_targets(project);

    EXPECT_EQ(target_names(result), (std::vector<std::string>{"app", "core"}));
    EXPECT_EQ(result.find_target("app")->dependencies, std::vector<std::string>{"core"});
    EXPECT_EQ(result.find_target("app")->definition_line, 3);
    EXPECT_EQ(result.directories().at(0).targets, (std::vector<std::string>{"app", "core"}));
}

TEST(ExternalFilter, KeepsTheDirectoriesWithoutTheExternalTargetsInTheirLists) {
    const auto result = without_external_targets(make_project_with_external());
    const auto& directories = result.directories();

    ASSERT_EQ(directories.size(), 3U);
    EXPECT_EQ(directories.at(0).source_path, ".");
    EXPECT_EQ(directories.at(0).parent, std::nullopt);
    EXPECT_EQ(directories.at(0).subdirectories, (std::vector<std::size_t>{1, 2}));
    EXPECT_EQ(directories.at(0).targets, std::vector<std::string>{"app"});
    EXPECT_EQ(directories.at(1).source_path, "lib");
    EXPECT_EQ(directories.at(1).parent, std::optional<std::size_t>{0});
    EXPECT_EQ(directories.at(1).targets, std::vector<std::string>{"lib"});
    EXPECT_EQ(directories.at(2).source_path, "build/_deps/zlib-src");
    EXPECT_EQ(directories.at(2).parent, std::optional<std::size_t>{0});
    EXPECT_EQ(directories.at(2).targets, std::vector<std::string>{});
}

TEST(ExternalFilter, KeepsTheDeclaredOptions) {
    const auto base = make_project_with_external();
    const std::vector<DeclaredOption> options{{.name = "ENABLE_TESTS", .help = "Build the tests"}};
    const Project project{base.directories(), base.targets(), {}, {}, {}, options};

    EXPECT_EQ(without_external_targets(project).options(), options);
}
