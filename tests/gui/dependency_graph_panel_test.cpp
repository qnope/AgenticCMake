#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <QItemSelectionModel>

#include "gui/dependency_graph_panel.h"
#include "gui/project_tree_panel.h"
#include "model/project.h"
#include "model/project_tree_model.h"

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

namespace {

// app -> {lib_b, lib_c, Qt6::Core} and lib_b -> {lib_c, Qt6::Core}, where Qt6::Core is an external target.
Project make_project_with_transitive_links() {
    return Project{
        {
            Directory{.source_path = ".", .parent = std::nullopt, .subdirectories = {},
                      .targets = {"app", "lib_b", "lib_c"}},
            Directory{.source_path = "/usr/lib/cmake/Qt6Core", .parent = std::nullopt, .subdirectories = {},
                      .targets = {"Qt6::Core"}, .external = true},
        },
        {
            Target{.name = "app", .type = TargetType::Executable, .directory = 0,
                   .dependencies = {"lib_b", "lib_c", "Qt6::Core"}},
            Target{.name = "lib_b", .type = TargetType::StaticLibrary, .directory = 0,
                   .dependencies = {"lib_c", "Qt6::Core"}},
            Target{.name = "lib_c", .type = TargetType::StaticLibrary, .directory = 0, .dependencies = {}},
            Target{.name = "Qt6::Core", .type = TargetType::SharedLibrary, .directory = 1, .dependencies = {},
                   .external = true},
        }};
}

}  // namespace

TEST(DependencyGraphPanel, GraphProjectDropsTheTransitiveDependenciesWhenTheExternalTargetsAreShown) {
    const auto result = gui::graph_project(make_project_with_transitive_links(), true);

    EXPECT_EQ(target_names(result), (std::vector<std::string>{"app", "lib_b", "lib_c", "Qt6::Core"}));
    EXPECT_EQ(result.find_target("app")->dependencies, std::vector<std::string>{"lib_b"});
    EXPECT_EQ(result.find_target("lib_b")->dependencies, (std::vector<std::string>{"lib_c", "Qt6::Core"}));
}

TEST(DependencyGraphPanel, GraphProjectDropsTheTransitiveDependenciesWhenTheExternalTargetsAreHidden) {
    const auto result = gui::graph_project(make_project_with_transitive_links(), false);

    EXPECT_EQ(target_names(result), (std::vector<std::string>{"app", "lib_b", "lib_c"}));
    EXPECT_EQ(result.find_target("app")->dependencies, std::vector<std::string>{"lib_b"});
    EXPECT_EQ(result.find_target("lib_b")->dependencies, std::vector<std::string>{"lib_c"});
}

namespace {

// The shared selection model of a project tree.
class GraphSelectionLinkTest : public testing::Test {
protected:
    GraphSelectionLinkTest() { icons_.setSourceModel(&tree_); }

    // A graph that records the names of the nodes it selects.
    gui::GraphSelectionLink::Selector recorder() {
        return [this](const std::string& name) { selected_nodes_.push_back(name); };
    }

    void select(const std::string& name) {
        selection_.setCurrentIndex(gui::target_index(icons_, name), QItemSelectionModel::ClearAndSelect);
    }

    model::ProjectTreeModel tree_{make_project_with_external(), "root"};
    gui::ProjectTreeIcons icons_;
    QItemSelectionModel selection_{&icons_};
    std::vector<std::string> selected_nodes_;
};

}  // namespace

TEST_F(GraphSelectionLinkTest, SettingTheCurrentIndexToATargetSelectsItsNodeInTheGraph) {
    const gui::GraphSelectionLink graph{selection_, recorder()};

    select("lib");

    EXPECT_EQ(selected_nodes_, std::vector<std::string>{"lib"});
}

TEST_F(GraphSelectionLinkTest, SettingTheCurrentIndexToADirectoryClearsTheNodeSelection) {
    const gui::GraphSelectionLink graph{selection_, recorder()};

    select("lib");
    selection_.setCurrentIndex(icons_.index(0, 0), QItemSelectionModel::ClearAndSelect);

    EXPECT_EQ(selected_nodes_, (std::vector<std::string>{"lib", ""}));
}

TEST_F(GraphSelectionLinkTest, ClearingTheCurrentIndexClearsTheNodeSelection) {
    const gui::GraphSelectionLink graph{selection_, recorder()};

    select("lib");
    selection_.clearCurrentIndex();

    EXPECT_EQ(selected_nodes_, (std::vector<std::string>{"lib", ""}));
}

TEST_F(GraphSelectionLinkTest, ClickingANodeMakesItsTargetTheCurrentIndex) {
    gui::GraphSelectionLink graph{selection_, recorder()};

    graph.node_clicked("lib");

    EXPECT_EQ(selection_.currentIndex(), gui::target_index(icons_, "lib"));
    EXPECT_TRUE(selection_.isSelected(gui::target_index(icons_, "lib")));
    EXPECT_TRUE(selected_nodes_.empty());
}

TEST_F(GraphSelectionLinkTest, OneChangeOfTheCurrentIndexNotifiesItsObserversOnce) {
    // Like the scene, the graph reports the node it selects as if the user had clicked it.
    gui::GraphSelectionLink* graph = nullptr;
    gui::GraphSelectionLink linked{selection_, [&](const std::string& name) {
                                       selected_nodes_.push_back(name);
                                       graph->node_clicked(name);
                                   }};
    graph = &linked;
    int changes = 0;
    QObject::connect(&selection_, &QItemSelectionModel::currentChanged, [&changes] { ++changes; });

    select("lib");
    linked.node_clicked("app");

    EXPECT_EQ(changes, 2);
    EXPECT_EQ(selected_nodes_, std::vector<std::string>{"lib"});
}

TEST_F(GraphSelectionLinkTest, RedrawingTheGraphSelectsTheNodeOfTheCurrentTargetAgainQuietly) {
    gui::GraphSelectionLink graph{selection_, recorder()};
    select("lib");
    int changes = 0;
    QObject::connect(&selection_, &QItemSelectionModel::currentChanged, [&changes] { ++changes; });

    graph.graph_redrawn();

    EXPECT_EQ(selected_nodes_, (std::vector<std::string>{"lib", "lib"}));
    EXPECT_EQ(changes, 0);
    EXPECT_EQ(selection_.currentIndex(), gui::target_index(icons_, "lib"));
}

TEST_F(GraphSelectionLinkTest, RedrawingTheGraphWithNoCurrentTargetSelectsNoNode) {
    gui::GraphSelectionLink graph{selection_, recorder()};

    graph.graph_redrawn();

    EXPECT_EQ(selected_nodes_, std::vector<std::string>{""});
}
