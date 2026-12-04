#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "gui/dependency_graph_panel.h"
#include "model/project.h"

using namespace agentic_cmake;
using model::Directory;
using model::Project;
using model::Target;
using model::TargetType;

namespace {

// app -> {lib, zlib}, where zlib is an external target.
Project make_project_with_external() {
    return Project{
        {
            Directory{.source_path = ".", .parent = std::nullopt, .subdirectories = {1}, .targets = {"app", "lib"}},
            Directory{.source_path = "build/_deps/zlib-src", .parent = 0, .subdirectories = {},
                      .targets = {"zlib"}, .external = true},
        },
        {
            Target{.name = "app", .type = TargetType::Executable, .directory = 0, .dependencies = {"lib", "zlib"}},
            Target{.name = "lib", .type = TargetType::StaticLibrary, .directory = 0, .dependencies = {}},
            Target{.name = "zlib", .type = TargetType::StaticLibrary, .directory = 1, .dependencies = {},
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

TEST(DependencyGraphPanel, GraphProjectKeepsTheExternalTargetsWhenTheyAreShown) {
    const auto result = gui::graph_project(make_project_with_external(), true);

    EXPECT_EQ(target_names(result), (std::vector<std::string>{"app", "lib", "zlib"}));
    EXPECT_EQ(result.find_target("app")->dependencies, (std::vector<std::string>{"lib", "zlib"}));
    EXPECT_TRUE(result.find_target("zlib")->external);
    EXPECT_EQ(result.directories().size(), 2U);
}

TEST(DependencyGraphPanel, GraphProjectRemovesTheExternalTargetsWhenTheyAreHidden) {
    const auto result = gui::graph_project(make_project_with_external(), false);

    EXPECT_EQ(target_names(result), (std::vector<std::string>{"app", "lib"}));
    EXPECT_EQ(result.find_target("app")->dependencies, std::vector<std::string>{"lib"});
}
