#include <gtest/gtest.h>

#include <QGraphicsLineItem>
#include <QGraphicsRectItem>
#include <QGraphicsSimpleTextItem>

#include <string>
#include <vector>

#include "test_application.h"

import agentic_cmake.model.project;
import agentic_cmake.gui.dependency_graph_scene;

using namespace agentic_cmake::model;
using agentic_cmake::gui::DependencyGraphScene;

namespace {

struct ApplicationEnvironment : testing::Environment {
    void SetUp() override { test_application(); }
};
[[maybe_unused]] testing::Environment* const application_environment =
    testing::AddGlobalTestEnvironment(new ApplicationEnvironment);

Target target(std::string name, TargetType type, std::vector<std::string> dependencies = {}) {
    return Target{.name = std::move(name), .type = type, .dependencies = std::move(dependencies)};
}

Project project(std::vector<Target> targets) { return Project{{Directory{.source_path = "."}}, std::move(targets)}; }

QString label_of(const QGraphicsItem* node) {
    for (const auto* child : node->childItems()) {
        if (const auto* text = dynamic_cast<const QGraphicsSimpleTextItem*>(child)) {
            return text->text();
        }
    }
    return {};
}

QColor color_of(const QGraphicsRectItem* node) { return node->brush().color(); }

TEST(DependencyGraphSceneTest, HasOneNamedNodePerTarget) {
    DependencyGraphScene scene;
    scene.show_project(project({target("app", TargetType::Executable), target("core", TargetType::StaticLibrary),
                                target("util", TargetType::InterfaceLibrary)}));
    ASSERT_EQ(scene.nodes().size(), 3u);
    EXPECT_EQ(label_of(scene.node("app")), "app");
    EXPECT_EQ(label_of(scene.node("core")), "core");
    EXPECT_EQ(label_of(scene.node("util")), "util");
}

TEST(DependencyGraphSceneTest, ColorsNodesByTargetType) {
    DependencyGraphScene scene;
    scene.show_project(project({target("app", TargetType::Executable), target("tool", TargetType::Executable),
                                target("core", TargetType::SharedLibrary)}));
    EXPECT_EQ(color_of(scene.node("app")), color_of(scene.node("tool")));
    EXPECT_NE(color_of(scene.node("app")), color_of(scene.node("core")));
}

TEST(DependencyGraphSceneTest, PlacesHigherRowsAbove) {
    DependencyGraphScene scene;
    scene.show_project(project({target("app", TargetType::Executable, {"core"}),
                                target("core", TargetType::StaticLibrary)}));
    EXPECT_LT(scene.node("app")->sceneBoundingRect().center().y(),
              scene.node("core")->sceneBoundingRect().center().y());
}

TEST(DependencyGraphSceneTest, DrawsOneArrowPerDependency) {
    DependencyGraphScene scene;
    scene.show_project(project({target("app", TargetType::Executable, {"core", "util"}),
                                target("core", TargetType::StaticLibrary), target("util", TargetType::StaticLibrary)}));
    const auto arrows = scene.arrows();
    ASSERT_EQ(arrows.size(), 2u);
    const auto app = scene.node("app")->sceneBoundingRect().adjusted(-1, -1, 1, 1);
    for (const auto* arrow : arrows) {
        const auto line = arrow->mapToScene(arrow->line().p1());
        const auto end = arrow->mapToScene(arrow->line().p2());
        EXPECT_TRUE(app.contains(line));
        const bool at_core = scene.node("core")->sceneBoundingRect().adjusted(-1, -1, 1, 1).contains(end);
        const bool at_util = scene.node("util")->sceneBoundingRect().adjusted(-1, -1, 1, 1).contains(end);
        EXPECT_TRUE(at_core || at_util);
    }
}

TEST(DependencyGraphSceneTest, NewProjectReplacesAllItems) {
    DependencyGraphScene scene;
    scene.show_project(project({target("app", TargetType::Executable, {"core"}),
                                target("core", TargetType::StaticLibrary)}));
    scene.show_project(project({target("other", TargetType::Utility)}));
    ASSERT_EQ(scene.nodes().size(), 1u);
    EXPECT_EQ(label_of(scene.node("other")), "other");
    EXPECT_EQ(scene.node("app"), nullptr);
    EXPECT_TRUE(scene.arrows().empty());
}

}  // namespace
