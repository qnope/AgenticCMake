#include <gtest/gtest.h>

#include <QApplication>
#include <QGraphicsRectItem>
#include <QGraphicsView>
#include <QMouseEvent>
#include <QScrollBar>
#include <QWheelEvent>

#include <string>
#include <vector>

#include "test_application.h"

import agentic_cmake.model.project;
import agentic_cmake.gui.dependency_graph_panel;

using namespace agentic_cmake::model;
using agentic_cmake::gui::DependencyGraphPanel;

namespace {

struct ApplicationEnvironment : testing::Environment {
    void SetUp() override { test_application(); }
};
[[maybe_unused]] testing::Environment* const application_environment =
    testing::AddGlobalTestEnvironment(new ApplicationEnvironment);

Project chain() {
    return Project{{Directory{.source_path = "."}},
                   {Target{.name = "app", .type = TargetType::Executable, .dependencies = {"core"}},
                    Target{.name = "core", .type = TargetType::StaticLibrary, .dependencies = {"util"}},
                    Target{.name = "util", .type = TargetType::StaticLibrary}}};
}

class GraphViewTest : public ::testing::Test {
protected:
    void SetUp() override {
        panel.resize(120, 120);
        panel.show_project(chain());
        panel.on_target_clicked([this](const std::string& name) { clicked.push_back(name); });
        panel.show();
        QApplication::processEvents();
    }

    QGraphicsView& view() { return *panel.view(); }
    QWidget& viewport() { return *view().viewport(); }

    void wheel(int delta) {
        const QPointF at(10, 10);
        QWheelEvent event(at, viewport().mapToGlobal(at), {}, {0, delta}, Qt::NoButton, Qt::NoModifier,
                          Qt::NoScrollPhase, false);
        QApplication::sendEvent(&viewport(), &event);
    }

    void mouse(QEvent::Type type, QPoint at, Qt::MouseButton button, Qt::MouseButtons buttons) {
        QMouseEvent event(type, QPointF(at), viewport().mapToGlobal(QPointF(at)), button, buttons, Qt::NoModifier);
        QApplication::sendEvent(&viewport(), &event);
    }

    void click_node(const std::string& name) {
        const auto at = view().mapFromScene(panel.scene().node(name)->sceneBoundingRect().center());
        mouse(QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
        mouse(QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
    }

    QPoint scroll() const {
        return {panel.view()->horizontalScrollBar()->value(), panel.view()->verticalScrollBar()->value()};
    }

    DependencyGraphPanel panel;
    std::vector<std::string> clicked;
};

TEST_F(GraphViewTest, WheelUpZoomsInAndDownZoomsOut) {
    const double initial = view().transform().m11();
    wheel(120);
    EXPECT_GT(view().transform().m11(), initial);
    wheel(-120);
    wheel(-120);
    EXPECT_LT(view().transform().m11(), initial);
}

TEST_F(GraphViewTest, DraggingBackgroundPansWithoutMovingNodes) {
    wheel(120);
    wheel(120);
    wheel(120);
    QApplication::processEvents();
    view().centerOn(panel.scene().node("core"));
    const auto node_position = panel.scene().node("core")->scenePos();
    const auto before = scroll();
    QPoint at(2, 2);
    ASSERT_EQ(view().itemAt(at), nullptr);
    mouse(QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
    mouse(QEvent::MouseMove, at + QPoint(30, 30), Qt::NoButton, Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, at + QPoint(30, 30), Qt::LeftButton, Qt::NoButton);
    EXPECT_NE(scroll(), before);
    EXPECT_EQ(panel.scene().node("core")->scenePos(), node_position);
}

TEST_F(GraphViewTest, DraggingANodeDoesNotMoveIt) {
    const auto position = panel.scene().node("core")->scenePos();
    const auto at = view().mapFromScene(panel.scene().node("core")->sceneBoundingRect().center());
    mouse(QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
    mouse(QEvent::MouseMove, at + QPoint(20, 20), Qt::NoButton, Qt::LeftButton);
    mouse(QEvent::MouseButtonRelease, at + QPoint(20, 20), Qt::LeftButton, Qt::NoButton);
    EXPECT_EQ(panel.scene().node("core")->scenePos(), position);
}

TEST_F(GraphViewTest, ClickingANodeEmitsItsName) {
    view().centerOn(panel.scene().node("core"));
    click_node("core");
    EXPECT_EQ(clicked, std::vector<std::string>{"core"});
}

TEST_F(GraphViewTest, SelectTargetSelectsAndCentersWithoutEmitting) {
    view().scale(4, 4);
    view().centerOn(panel.scene().node("app"));
    panel.select_target("util");
    const auto* util = panel.scene().node("util");
    EXPECT_TRUE(util->isSelected());
    const auto center = view().mapToScene(viewport().rect().center());
    EXPECT_TRUE(util->sceneBoundingRect().adjusted(-5, -5, 5, 5).contains(center));
    EXPECT_TRUE(clicked.empty());
}

}  // namespace
