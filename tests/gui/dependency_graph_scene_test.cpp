#include <gtest/gtest.h>

#include <QColor>
#include <QLineF>
#include <QPen>
#include <QRectF>

import std;
import agentic_cmake.model.project;
import agentic_cmake.gui.dependency_graph_scene;
import agentic_cmake.gui.graph_view;

using namespace agentic_cmake::model;
using namespace agentic_cmake::gui;

namespace {

Target target(std::string name, TargetType type, std::vector<std::string> dependencies = {}) {
    return Target{.name = std::move(name), .type = type, .dependencies = std::move(dependencies)};
}

Project project(std::vector<Target> targets) { return Project{{Directory{.source_path = "."}}, std::move(targets)}; }

const NodeBox& box(const std::vector<NodeBox>& boxes, const std::string& name) {
    const auto found = std::ranges::find(boxes, name, &NodeBox::name);
    EXPECT_NE(found, boxes.end()) << name;
    return *found;
}

bool touches(const QRectF& rect, QPointF point) { return rect.adjusted(-1, -1, 1, 1).contains(point); }

}  // namespace

TEST(DependencyGraphSceneTest, HasOneNamedNodePerTarget) {
    const auto boxes = node_boxes(project({target("app", TargetType::Executable),
                                           target("core", TargetType::StaticLibrary),
                                           target("util", TargetType::InterfaceLibrary)}));
    ASSERT_EQ(boxes.size(), 3u);
    std::vector<std::string> names;
    for (const auto& node : boxes) names.push_back(node.name);
    std::ranges::sort(names);
    EXPECT_EQ(names, (std::vector<std::string>{"app", "core", "util"}));
}

TEST(DependencyGraphSceneTest, ColorsNodesByTargetType) {
    const auto boxes = node_boxes(project({target("app", TargetType::Executable),
                                           target("tool", TargetType::Executable),
                                           target("core", TargetType::SharedLibrary)}));
    EXPECT_EQ(box(boxes, "app").color, box(boxes, "tool").color);
    EXPECT_NE(box(boxes, "app").color, box(boxes, "core").color);
}

TEST(DependencyGraphSceneTest, PlacesHigherRowsAbove) {
    const auto boxes = node_boxes(project({target("app", TargetType::Executable, {"core"}),
                                           target("core", TargetType::StaticLibrary)}));
    EXPECT_LT(box(boxes, "app").rect.center().y(), box(boxes, "core").rect.center().y());
}

TEST(DependencyGraphSceneTest, DrawsOneArrowPerDependencyFromTheTargetToItsDependency) {
    const auto graph = project({target("app", TargetType::Executable, {"core", "util"}),
                                target("core", TargetType::StaticLibrary), target("util", TargetType::StaticLibrary)});
    const auto boxes = node_boxes(graph);
    const auto lines = dependency_lines(graph, boxes);
    ASSERT_EQ(lines.size(), 2u);
    for (const auto& line : lines) {
        EXPECT_TRUE(touches(box(boxes, "app").rect, line.p1()));
        EXPECT_TRUE(touches(box(boxes, "core").rect, line.p2()) || touches(box(boxes, "util").rect, line.p2()));
    }
}

TEST(DependencyGraphSceneTest, SelectedNodeIsVisiblyMarked) {
    const auto selected = node_pen(true);
    const auto other = node_pen(false);
    EXPECT_GE(selected.widthF(), 3.0);
    EXPECT_NE(selected.color(), other.color());
}

TEST(GraphView, WheelUpZoomsInAndDownZoomsOut) {
    EXPECT_GT(zoom_factor(120), 1.0);
    EXPECT_LT(zoom_factor(-120), 1.0);
    EXPECT_DOUBLE_EQ(zoom_factor(0), 1.0);
}
