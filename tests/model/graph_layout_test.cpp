#include <gtest/gtest.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

import agentic_cmake.model.project;
import agentic_cmake.model.graph_layout;

using namespace agentic_cmake::model;

namespace {

using Edges = std::vector<std::pair<std::string, std::vector<std::string>>>;

Project make_project(const Edges& edges) {
    std::vector<Target> targets;
    for (const auto& [name, dependencies] : edges) {
        targets.push_back(Target{.name = name, .dependencies = dependencies});
    }
    return Project{{Directory{.source_path = "."}}, std::move(targets)};
}

NodePlacement placement_of(const GraphLayout& layout, const std::string& name) {
    for (const auto& placement : layout) {
        if (placement.name == name) {
            return placement;
        }
    }
    ADD_FAILURE() << "no placement for " << name;
    return {};
}

int row_of(const GraphLayout& layout, const std::string& name) {
    return placement_of(layout, name).row;
}

}  // namespace

TEST(GraphLayout, TargetWithNoDependencyIsOnBottomRow) {
    const auto layout = layout_graph(make_project({{"a", {}}}));
    ASSERT_EQ(layout.size(), 1U);
    EXPECT_EQ(row_of(layout, "a"), 0);
}

TEST(GraphLayout, DependentIsOneRowAboveItsDependency) {
    const auto layout = layout_graph(make_project({{"a", {"b"}}, {"b", {}}}));
    EXPECT_EQ(row_of(layout, "b"), 0);
    EXPECT_EQ(row_of(layout, "a"), 1);
}

TEST(GraphLayout, TargetIsJustAboveItsHighestDependency) {
    const auto layout = layout_graph(make_project({{"a", {"c", "b"}}, {"b", {"c"}}, {"c", {}}}));
    EXPECT_EQ(row_of(layout, "c"), 0);
    EXPECT_EQ(row_of(layout, "b"), 1);
    EXPECT_EQ(row_of(layout, "a"), 2);
}

TEST(GraphLayout, IndependentTargetsShareBottomRowAtDifferentPositions) {
    const auto layout = layout_graph(make_project({{"a", {}}, {"b", {}}}));
    const auto a = placement_of(layout, "a");
    const auto b = placement_of(layout, "b");
    EXPECT_EQ(a.row, 0);
    EXPECT_EQ(b.row, 0);
    EXPECT_NE(a.column, b.column);
}

TEST(GraphLayout, AcceptanceExampleHasExpectedRowsAndDistinctPlaces) {
    const auto layout = layout_graph(
        make_project({{"app", {"core", "util"}}, {"core", {"util"}}, {"tool", {"util"}}, {"util", {}}}));
    EXPECT_EQ(row_of(layout, "util"), 0);
    EXPECT_EQ(row_of(layout, "core"), 1);
    EXPECT_EQ(row_of(layout, "tool"), 1);
    EXPECT_EQ(row_of(layout, "app"), 2);
    std::set<std::pair<int, int>> places;
    for (const auto& placement : layout) {
        places.insert({placement.row, placement.column});
    }
    EXPECT_EQ(places.size(), 4U);
}

TEST(GraphLayout, EveryArrowPointsDownInFixedGraph) {
    const Edges edges{{"e", {"a", "c"}}, {"a", {"b", "d"}}, {"b", {}},        {"c", {"d", "f"}},
                      {"d", {"b"}},      {"f", {}},         {"g", {"e", "f"}}, {"h", {}}};
    const auto layout = layout_graph(make_project(edges));
    ASSERT_EQ(layout.size(), edges.size());
    for (const auto& [name, dependencies] : edges) {
        for (const auto& dependency : dependencies) {
            EXPECT_GT(row_of(layout, name), row_of(layout, dependency)) << name << " -> " << dependency;
        }
    }
}

TEST(GraphLayout, CycleStillGivesEveryTargetARow) {
    const auto layout = layout_graph(make_project({{"a", {"b"}}, {"b", {"a"}}}));
    ASSERT_EQ(layout.size(), 2U);
    EXPECT_GE(row_of(layout, "a"), 0);
    EXPECT_GE(row_of(layout, "b"), 0);
}

TEST(GraphLayout, SelfDependencyStillGivesARow) {
    const auto layout = layout_graph(make_project({{"a", {"a"}}}));
    ASSERT_EQ(layout.size(), 1U);
    EXPECT_EQ(row_of(layout, "a"), 0);
}

TEST(GraphLayout, DependencyOnUnknownNameIsIgnored) {
    const auto layout = layout_graph(make_project({{"a", {"Qt6::Core"}}}));
    ASSERT_EQ(layout.size(), 1U);
    EXPECT_EQ(row_of(layout, "a"), 0);
}
