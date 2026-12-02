module;

#include <QGraphicsScene>
#include <QGraphicsView>
#include <QWidget>

#include "ui_dependency_graph_panel.h"

export module agentic_cmake.gui.dependency_graph_panel;

import std;

import agentic_cmake.model.project;
import agentic_cmake.gui.dependency_graph_scene;
import agentic_cmake.gui.graph_view;
import agentic_cmake.gui.palette;

export namespace agentic_cmake::gui {

// The panel of the dependency graph; it reports the target the user clicks.
class DependencyGraphPanel : public QWidget {
public:
    using Listener = std::function<void(const std::string&)>;

    explicit DependencyGraphPanel(QWidget* parent = nullptr) : QWidget(parent) {
        ui_.setupUi(this);
        ui_.view->setScene(&scene_);
        new GraphViewNavigation(*ui_.view);
        connect(&scene_, &QGraphicsScene::selectionChanged, this, [this] {
            scene_.mark_selection();
            notify();
        });
    }

    ~DependencyGraphPanel() override { disconnect(&scene_, nullptr, this, nullptr); }

    void show_project(const model::Project& project) {
        silent_ = true;
        scene_.show_project(project);
        silent_ = false;
    }

    // The colors of the nodes, used from the next show_project().
    void set_palette(const Palette& palette) { scene_.set_palette(palette); }

    // Shows the whole graph in the view, keeping its aspect ratio and never enlarging it.
    void fit_graph() {
        ui_.view->fitInView(scene_.sceneRect(), Qt::KeepAspectRatio);
        if (ui_.view->transform().m11() > 1) {
            ui_.view->resetTransform();
        }
    }

    void on_target_clicked(Listener listener) { listener_ = std::move(listener); }

    // Selects and centers the target's node without notifying the listener.
    void select_target(const std::string& name) {
        auto* node = scene_.node(name);
        if (!node) {
            return;
        }
        silent_ = true;
        scene_.clearSelection();
        node->setSelected(true);
        silent_ = false;
        ui_.view->centerOn(node);
    }

    [[nodiscard]] DependencyGraphScene& scene() { return scene_; }
    [[nodiscard]] QGraphicsView* view() const { return ui_.view; }

private:
    void notify() const {
        if (silent_ || !listener_) {
            return;
        }
        const auto selected = scene_.selectedItems();
        if (selected.size() == 1) {
            if (const auto name = scene_.name_of(selected.front()); !name.empty()) {
                listener_(name);
            }
        }
    }

    Ui::DependencyGraphPanel ui_;
    DependencyGraphScene scene_;
    Listener listener_;
    bool silent_ = false;
};

}  // namespace agentic_cmake::gui
